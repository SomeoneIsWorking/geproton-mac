/* Scalar SSE arithmetic leaves the rest of its destination register alone. Runs chains of addsd, subsd, mulsd, divsd,
 * sqrtsd and their float forms, mixed with moves and packed operations, and checks every register against the same steps
 * done one element at a time. A recompiler that shortens such chains has to keep the upper elements right.
 *
 *   x86_64-w64-mingw32-gcc -O2 -o sse_scalar64.exe sse_scalar.c
 *   i686-w64-mingw32-gcc -O2 -msse2 -mfpmath=sse -o sse_scalar32.exe sse_scalar.c
 *
 * Prints each wrong register. Exit code 0 when none is.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef union { double d[2]; float f[4]; unsigned long long q[2]; } __attribute__((aligned(16))) reg;

static int wrong, checked;

static void check(const char *name, int number, const reg *got, const reg *want)
{
    checked++;
    if (!memcmp(got, want, sizeof(*got))) return;
    wrong++;
    printf("WRONG %s xmm%d: %016llx %016llx, expected %016llx %016llx\n", name, number, got->q[0], got->q[1], want->q[0], want->q[1]);
}

/* CODE works on xmm0 to xmm3, loaded from r[0] to r[3] and stored back, in one block. */
#define RUN(code) \
    __asm__ volatile("movaps (%0), %%xmm0\n\tmovaps 16(%0), %%xmm1\n\tmovaps 32(%0), %%xmm2\n\tmovaps 48(%0), %%xmm3\n\t" code \
                     "movaps %%xmm0, (%0)\n\tmovaps %%xmm1, 16(%0)\n\tmovaps %%xmm2, 32(%0)\n\tmovaps %%xmm3, 48(%0)\n\t" \
                     : : "r"(r) : "xmm0", "xmm1", "xmm2", "xmm3", "memory", "cc")

static void test(const char *name, reg *r, reg *w)
{
    for (int i = 0; i < 4; i++) check(name, i, &r[i], &w[i]);
}

static void doubles(double a, double b, double c, double d)
{
    const reg start[4] = {{{a, 101}}, {{b, 102}}, {{c, 103}}, {{d, 104}}};
    reg r[4], w[4];
#define START() (memcpy(r, start, sizeof(r)), memcpy(w, start, sizeof(w)))

    START();
    RUN("addsd %%xmm1, %%xmm0\n\tmulsd %%xmm2, %%xmm0\n\tsubsd %%xmm3, %%xmm0\n\tdivsd %%xmm1, %%xmm0\n\t");
    w[0].d[0] = ((a + b) * c - d) / b;
    test("chain", r, w);

    START();
    RUN("mulsd %%xmm1, %%xmm0\n\tsqrtsd %%xmm0, %%xmm2\n\taddsd %%xmm2, %%xmm2\n\tsubsd %%xmm2, %%xmm3\n\taddsd %%xmm0, %%xmm0\n\t");
    w[0].d[0] = a * b + a * b;
    w[2].d[0] = sqrt(a * b) + sqrt(a * b);
    w[3].d[0] = d - w[2].d[0];
    test("across registers", r, w);

    START();
    RUN("addsd %%xmm1, %%xmm0\n\tmovaps %%xmm0, %%xmm2\n\tmulsd %%xmm3, %%xmm0\n\taddsd %%xmm0, %%xmm2\n\tmovsd %%xmm2, %%xmm1\n\taddsd %%xmm1, %%xmm3\n\t");
    w[0].d[0] = (a + b) * d;
    w[2].d[0] = (a + b) + w[0].d[0]; w[2].d[1] = 101;
    w[1].d[0] = w[2].d[0];
    w[3].d[0] = d + w[1].d[0];
    test("copies", r, w);

    /* a copy keeps its value when the original moves on, and a register filled anew forgets the old scalar */
    START();
    RUN("addsd %%xmm1, %%xmm0\n\tmovaps %%xmm0, %%xmm2\n\tmulsd %%xmm3, %%xmm0\n\tmovaps %%xmm2, %%xmm1\n\taddsd %%xmm0, %%xmm2\n\t"
        "addsd %%xmm1, %%xmm3\n\tmovaps 16(%0), %%xmm0\n\taddsd %%xmm0, %%xmm1\n\tmovlpd 32(%0), %%xmm0\n\taddsd %%xmm0, %%xmm0\n\t");
    w[1].d[0] = (a + b) + b; w[1].d[1] = 101;
    w[2].d[0] = (a + b) + (a + b) * d; w[2].d[1] = 101;
    w[3].d[0] = d + (a + b);
    w[0].d[0] = c + c; w[0].d[1] = 102;
    test("stale copies", r, w);

    START();
    RUN("addsd %%xmm1, %%xmm0\n\taddpd %%xmm0, %%xmm0\n\tmulsd %%xmm2, %%xmm0\n\tunpckhpd %%xmm0, %%xmm1\n\tsubsd %%xmm0, %%xmm1\n\tshufpd $1, %%xmm0, %%xmm0\n\taddsd %%xmm3, %%xmm0\n\t");
    w[0].d[0] = 202 + d; w[0].d[1] = ((a + b) + (a + b)) * c;
    w[1].d[0] = 102 - w[0].d[1]; w[1].d[1] = 202;
    test("packed between", r, w);

    START();
    RUN("addsd %%xmm1, %%xmm0\n\tcomisd %%xmm2, %%xmm0\n\tja 1f\n\taddsd %%xmm3, %%xmm0\n\t1:\n\tmulsd %%xmm0, %%xmm1\n\tmovsd 32(%0), %%xmm2\n\taddsd %%xmm0, %%xmm2\n\t");
    w[0].d[0] = a + b > c ? a + b : a + b + d;
    w[1].d[0] = b * w[0].d[0];
    w[2].d[0] = c + w[0].d[0]; w[2].d[1] = 0;
    test("compare, branch and load", r, w);
}

static void floats(float a, float b, float c, float d)
{
    const reg start[4] = {{.f = {a, 1, 2, 3}}, {.f = {b, 4, 5, 6}}, {.f = {c, 7, 8, 9}}, {.f = {d, 10, 11, 12}}};
    reg r[4], w[4];

    START();
    RUN("addss %%xmm1, %%xmm0\n\tmulss %%xmm2, %%xmm0\n\tsubss %%xmm3, %%xmm0\n\tdivss %%xmm1, %%xmm0\n\tsqrtss %%xmm1, %%xmm1\n\taddss %%xmm0, %%xmm1\n\t");
    w[0].f[0] = (float)((float)((float)((float)(a + b) * c) - d) / b);
    w[1].f[0] = (float)(sqrtf(b) + w[0].f[0]);
    test("float chain", r, w);

    /* a double on top of a float, and back: element 0 differs in size */
    START();
    RUN("addss %%xmm1, %%xmm0\n\taddsd %%xmm0, %%xmm2\n\tsubsd %%xmm2, %%xmm2\n\taddss %%xmm3, %%xmm2\n\tmulsd %%xmm2, %%xmm0\n\t");
    w[0].f[0] = a + b;
    w[2].d[0] = w[2].d[0] + w[0].d[0]; w[2].d[0] = w[2].d[0] - w[2].d[0];
    w[2].f[0] = w[2].f[0] + d;
    w[0].d[0] = w[0].d[0] * w[2].d[0];
    test("float and double", r, w);
}

int main(void)
{
    static const double values[][4] = {{1.5, 2.25, 3, 4}, {0.1, 0.7, -9, 1e10}, {1e300, 1e10, 1e-300, 5}, {3, 3, 3, 3}, {7, 1e-320, 2, 9}};
    for (unsigned i = 0; i < sizeof(values) / sizeof(*values); i++) {
        const double *v = values[i];
        doubles(v[0], v[1], v[2], v[3]);
    }
    floats(1.5f, 2.25f, 3, 4);
    floats(0.1f, 0.7f, -9, 1e10f);
    floats(1e30f, 1e5f, 1e-30f, 5);
    printf("%s scalar SSE: %d of %d registers wrong\n", wrong ? "FAIL" : "ok", wrong, checked);
    return wrong != 0;
}
