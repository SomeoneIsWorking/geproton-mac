/* What makes an x86-ordered load cost on this chip: the load itself, or what was stored before it?
   Each step stores and loads 8 values 8 bytes apart, the loads of the kind in the column.
     read only        no stores
     others stored    stores to a different 16 KB
     just stored      the loads read what this step stored
     stored N ago     the loads read what was stored N steps earlier
   Loads: plain ldr, ldapur (what FEX uses), ldr followed by dmb ishld, and ldr whose address depends on the
   load before it (which orders loads too), and "probe": ldr, then ldapurb of a byte nobody writes at an address that
   depends on the loaded value. The dependency orders the ldr before the probe, and the probe orders what follows, so
   the pair is as strong as ldapur. Stores: str or stlur. Result: ns a step, best of 5.
   Then the loop where this decided a game's speed (an audio filter that re-reads its limit from memory): float
   arithmetic into an array, stored plainly or ordered, with the limit's load plain or ordered. ns a pass.
   Build: clang -O2 -march=armv8.4-a load_order_cost.c -o load_order_cost   Usage: load_order_cost (no arguments) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static _Alignas(16384) uint8_t mem[65536], quiet[16384];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }

#define ST_str(o)   "str %[v], [%[s], #" #o "]\n"
#define ST_stlur(o) "stlur %[v], [%[s], #" #o "]\n"
#define ST_none(o)  ""
#define LD_ldr(o)    "ldr x9, [%[l], #" #o "]\n add x11, x11, x9\n"
#define LD_ldapur(o) "ldapur x9, [%[l], #" #o "]\n add x11, x11, x9\n"
#define LD_dmb(o)    "ldr x9, [%[l], #" #o "]\n dmb ishld\n add x11, x11, x9\n"
#define LD_dep(o)    "eor x10, x9, x9\n add x10, x10, %[l]\n ldr x9, [x10, #" #o "]\n add x11, x11, x9\n"
#define LD_probe(o)  "ldr x9, [%[l], #" #o "]\n add x10, %[p], x9, lsr #63\n ldapurb w10, [x10, #16]\n add x11, x11, x9\n"
#define EIGHT(X) X(0) X(8) X(16) X(24) X(32) X(40) X(48) X(56)

#define KERNEL(st, ld) static double run_##st##_##ld(int away, int ago) { \
  double best = 1e30; uint64_t v = 1; \
  for (int r = 0; r < 5; r++) { double t = now(); \
    for (int i = 0; i < 2000000; i++) { \
      uint8_t *s = mem + (i & 255) * 64, *l = mem + away * 16384 + ((i - ago) & 255) * 64; \
      __asm__ volatile(EIGHT(ST_##st) EIGHT(LD_##ld) : [v] "+r"(v) : [s] "r"(s), [l] "r"(l), [p] "r"(quiet) : "x9", "x10", "x11", "memory"); } \
    t = (now() - t) / 2000000; if (t < best) best = t; } \
  return best; }
#define KERNELS(st) KERNEL(st, ldr) KERNEL(st, ldapur) KERNEL(st, dmb) KERNEL(st, dep) KERNEL(st, probe)
KERNELS(none) KERNELS(str) KERNELS(stlur)

#define ROW(name, st, away, ago) printf("%-32s%8.2f%8.2f%8.2f%8.2f%8.2f\n", name, run_##st##_ldr(away, ago), \
  run_##st##_ldapur(away, ago), run_##st##_dmb(away, ago), run_##st##_dep(away, ago), run_##st##_probe(away, ago))

static _Alignas(16384) float in[4096], filter[4096], out[4096];
static _Alignas(16384) int limit[16] = {2048};
#define PUT_str(r, o) "str " #r ", [%[C], #" #o "]\n"
#define PUT_stlur(r, o) "fmov w10, " #r "\n stlur w10, [%[C], #" #o "]\n"
#define FILTER(st, ld) static double filter_##st##_##ld(void) { \
  double best = 1e30; \
  for (int r = 0; r < 7; r++) { double t = now(); \
    for (int k = 0; k < 4000; k++) { float *a = in, *b = filter, *c = out; uint64_t i = 0; \
      __asm__ volatile("1: ldr s4, [%[A]]\n ldr s1, [%[B]]\n ldr s3, [%[A], #4]\n ldr s2, [%[B], #4]\n" \
        "fmul s0, s4, s2\n fmul s4, s4, s1\n fmul s5, s1, s3\n fmul s3, s3, s2\n" \
        "ldr s2, [%[C]]\n fadd s4, s4, s2\n fsub s4, s4, s3\n fadd s5, s5, s0\n" PUT_##st(s4, 0) \
        "ldr s2, [%[C], #4]\n fadd s5, s5, s2\n" PUT_##st(s5, 4) \
        "add %[A], %[A], #8\n add %[B], %[B], #8\n add %[C], %[C], #8\n add %w[i], %w[i], #1\n" \
        #ld " w9, [%[N]]\n cmp %w[i], w9\n b.lt 1b\n" \
        : [A] "+r"(a), [B] "+r"(b), [C] "+r"(c), [i] "+r"(i) : [N] "r"(limit) \
        : "x9", "x10", "s0", "s1", "s2", "s3", "s4", "s5", "cc", "memory"); } \
    t = (now() - t) / 4000 / 2048; if (t < best) best = t; } \
  return best; }
FILTER(str, ldr) FILTER(str, ldapur) FILTER(stlur, ldr) FILTER(stlur, ldapur)

int main(int argc, char **argv) {
  if (argc > 1) { puts("load_order_cost: ns for 8 stores and 8 loads by kind of load; no arguments (see the source)"); return 0; }
  memset(mem, 0, sizeof mem);
  printf("%-32s%8s%8s%8s%8s%8s\n", "", "ldr", "ldapur", "ldr+dmb", "depend", "probe");
  run_none_ldr(0, 0); /* lets the clock come up */
  ROW("read only", none, 0, 0);
  ROW("str, others stored", str, 1, 0);
  ROW("stlur, others stored", stlur, 1, 0);
  ROW("str, just stored", str, 0, 0);
  ROW("stlur, just stored", stlur, 0, 0);
  ROW("str, stored 4 ago", str, 0, 4);
  ROW("stlur, stored 4 ago", stlur, 0, 4);
  ROW("str, stored 32 ago", str, 0, 32);
  ROW("stlur, stored 32 ago", stlur, 0, 32);
  printf("\n%-32s%8s%8s\n", "audio filter, limit read by", "ldr", "ldapur");
  printf("%-32s%8.2f%8.2f\n", "floats stored by str", filter_str_ldr(), filter_str_ldapur());
  printf("%-32s%8.2f%8.2f\n", "floats stored by stlur", filter_stlur_ldr(), filter_stlur_ldapur());
}
