// Builds with: clang -O2 -march=armv8.4-a (macOS, Linux, Android). Cost of x86
// memory order when a per-thread table says which 64 KB granules only this
// thread has touched.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e9 + t.tv_nsec;
}
#define CHK(a) "lsr x9, " a ", #16\n ldrb w9, [%[tab], x9]\n cbnz w9, 9f\n"
#define NOC(a) ""
// lifting step: d[i] -= (s[i]+s[i+1])>>1, then read d[i] back into s[i]
#define LIFT(name, C, C1, LD, ST)                                              \
  static void name(char *s, char *d, long n, char *tab) {                      \
    __asm__ volatile(                                                          \
        "1:\n" C1("%[s]") C1("%[d]") C("%[s]") LD " w10, [%[s]]\n" C("%[s]")   \
            LD " w11, [%[s], #4]\n" C("%[d]") LD                               \
        " w12, [%[d]]\n"                                                       \
        "add w10, w10, w11\n sub w12, w12, w10, asr #1\n" C("%[d]") ST         \
        " w12, [%[d]]\n" C("%[d]") LD " w13, [%[d]]\n" C("%[s]") LD            \
        " w10, [%[s]]\n add w10, w10, w13, asr #2\n" C("%[s]") ST              \
        " w10, [%[s]]\n"                                                       \
        "add %[s], %[s], #4\n add %[d], %[d], #4\n subs %[n], %[n], #1\n "     \
        "b.ne 1b\n b 8f\n 9: brk #1\n 8:\n"                                    \
        : [s] "+r"(s), [d] "+r"(d), [n] "+r"(n)                                \
        : [tab] "r"(tab)                                                       \
        : "x9", "x10", "x11", "x12", "x13", "memory", "cc");                   \
  }
LIFT(l_plain, NOC, NOC, "ldur", "stur")
LIFT(l_order, NOC, NOC, "ldapur", "stlur")
LIFT(l_each, CHK, NOC, "ldur", "stur")
LIFT(l_base, NOC, CHK, "ldur", "stur")
#define RND(name, C, LD)                                                       \
  static void name(char *s, char *d, long n, char *tab) {                      \
    uint64_t m = (uint64_t)d - 1, x = 88172645463325252ull;                    \
    __asm__ volatile(                                                          \
        "1:\n eor %[x],%[x],%[x],lsl #13\n eor %[x],%[x],%[x],lsr #7\n eor "   \
        "%[x],%[x],%[x],lsl #17\n and x11,%[x],%[m]\n and x11,x11,#~7\n add "  \
        "x11,x11,%[s]\n" C("x11") LD                                           \
        " x10, [x11]\n add x12,x12,x10\n subs %[n],%[n],#1\n b.ne 1b\n b "     \
        "8f\n 9: brk #1\n 8:\n"                                                \
        : [x] "+r"(x), [n] "+r"(n)                                             \
        : [s] "r"(s), [m] "r"(m), [tab] "r"(tab)                               \
        : "x9", "x10", "x11", "x12", "memory", "cc");                          \
  }
RND(r_plain, NOC, "ldur")
RND(r_order, NOC, "ldapur")
RND(r_each, CHK, "ldur")
// Android tags malloc pointers in the top byte, which would index past the
// table.
static char *buffer(long size) {
  char *p =
      mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (p == MAP_FAILED) {
    perror("buffer");
    exit(1);
  }
  memset(p, 1, size);
  return p;
}
typedef void (*F)(char *, char *, long, char *);
static double best(F f, char *s, char *d, long n, int reps, char *tab) {
  double b = 1e30;
  for (int i = 0; i < 9; i++) {
    double t = now();
    for (int r = 0; r < reps; r++)
      f(s, d, n, tab);
    t = (now() - t) / ((double)n * reps);
    if (t < b)
      b = t;
  }
  return b;
}
int main(void) {
  char *tab = mmap(0, 1ul << 32, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  if (tab == MAP_FAILED) {
    perror("table");
    return 1;
  }
  F lf[] = {l_plain, l_order, l_each, l_base},
    rf[] = {r_plain, r_order, r_each};
  puts("lifting step with read-back, ns per element: plain, ordered, check per "
       "access, check per base");
  for (long kb = 16; kb <= 65536; kb *= 16) {
    long n = kb * 1024 / 8;
    char *s = buffer(n * 4 + 64), *d = buffer(n * 4 + 64);
    printf("%6ld KB", kb);
    for (int i = 0; i < 4; i++)
      printf(" %7.2f",
             best(lf[i], s, d, n, kb > 4096 ? 1 : (int)(16384 / kb), tab));
    puts("");
    munmap(s, n * 4 + 64);
    munmap(d, n * 4 + 64);
  }
  puts("random reads, ns each: plain, ordered, check per access");
  for (long kb = 128; kb <= 131072; kb *= 32) {
    long b = kb * 1024;
    char *s = buffer(b);
    printf("%6ld KB", kb);
    for (int i = 0; i < 3; i++)
      printf(" %7.2f", best(rf[i], s, (char *)b, 2000000, 1, tab));
    puts("");
    munmap(s, b);
  }
}
