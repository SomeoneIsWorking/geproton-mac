/* Integers through the x87 unit: 64-bit copies, as old compilers' atomics and copy loops make them, keep every bit,
   and a value that doesn't fit gives the smallest integer, as on an x86 processor.
   Build: i686-w64-mingw32-gcc -O2 x87_integers.c -o x87_integers32.exe   Exits 0 if all are right. */
#include <stdint.h>
#include <stdio.h>

static uint64_t copy(uint64_t v) {
  volatile uint64_t in = v, out = 0;
  __asm__ volatile("fildll %1\n\tfistpll %0" : "=m"(out) : "m"(in) : "st");
  return out;
}

static uint64_t copy_pair(uint64_t a, uint64_t b, uint64_t *second) {
  volatile uint64_t in[2] = {a, b}, out[2] = {0, 0};
  __asm__ volatile("fildll %2\n\tfildll %3\n\tfxch\n\tfistpll %0\n\tfistpll %1"
                   : "=m"(out[0]), "=m"(out[1]) : "m"(in[0]), "m"(in[1]) : "st", "st(1)");
  *second = out[1];
  return out[0];
}

/* the load and the store in different blocks of code */
__attribute__((noinline)) static uint64_t copy_across(uint64_t v, volatile int *branch) {
  volatile uint64_t in = v, out = 0;
  __asm__ volatile("fildll %1\n\tcmpl $0, %2\n\tje 1f\n\tnop\n1:\n\tfistpll %0" : "=m"(out) : "m"(in), "m"(*branch) : "st", "cc");
  return out;
}

static int stores(double value, int16_t want16, int32_t want32, int64_t want64) {
  volatile double in = value;
  volatile int16_t r16 = 1;
  volatile int32_t r32 = 1;
  volatile int64_t r64 = 1;
  __asm__ volatile("fldl %3\n\tfists %0\n\tfistl %1\n\tfistpll %2" : "=m"(r16), "=m"(r32), "=m"(r64) : "m"(in) : "st");
  int ok = r16 == want16 && r32 == want32 && r64 == want64;
  if (!ok) printf("%g: stored as %d, %d, %lld\n", value, r16, (int)r32, (long long)r64);
  return !ok;
}

int main(void) {
  static const uint64_t values[] = {0x123456789abcdef1, 0x7fffffffffffffff, 0x8000000000000001, 0xffffffffffffffff,
                                    0x0020000000000001, 0x3ff0000000000001, 0, 1};
  volatile int branch = 0;
  int bad = 0;
  for (unsigned i = 0; i < sizeof(values) / sizeof(*values); i++) {
    uint64_t v = values[i], w = values[(i + 1) % 8], second;
    uint64_t one = copy(v), first = copy_pair(v, w, &second), across = copy_across(v, &branch);
    int ok = one == v && first == v && second == w && across == v;
    if (!ok) printf("%016llx: copy %016llx pair %016llx %016llx across %016llx\n", v, one, first, second, across);
    bad += !ok;
  }
  bad += stores(2.5, 2, 2, 2);
  bad += stores(-3.5, -4, -4, -4);
  bad += stores(-0.0, 0, 0, 0);
  bad += stores(70000.0, INT16_MIN, 70000, 70000);
  bad += stores(-1e10, INT16_MIN, INT32_MIN, -10000000000);
  bad += stores(1e10, INT16_MIN, INT32_MIN, 10000000000);
  bad += stores(1e30, INT16_MIN, INT32_MIN, INT64_MIN);
  bad += stores(0.0 / (volatile double){0.0}, INT16_MIN, INT32_MIN, INT64_MIN);
  printf("%s: %d of 16 values wrong\n", bad ? "FAILED" : "ok", bad);
  return bad != 0;
}
