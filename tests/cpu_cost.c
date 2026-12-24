/*
 * What running x86 code costs under a runner: five loops, each timed three times with the best kept,
 * with a checksum that must agree between runners. Compare two runners' lines for the same bitness.
 *
 *   integer   hashing in registers only
 *   float     SSE2 double arithmetic
 *   memory    loads and stores through pointers in the nearest cache, where x86's memory order costs most
 *   atomic    8 threads on one counter
 *   order     two threads passing messages through plain memory: any message seen out of order fails
 *
 *   x86_64-w64-mingw32-gcc -O2 -o cpu_cost64.exe cpu_cost.c
 *   i686-w64-mingw32-gcc -O2 -msse2 -mfpmath=sse -o cpu_cost32.exe cpu_cost.c
 *
 * Exit code 0 when no message was seen out of order.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <windows.h>

static double now(void)
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / f.QuadPart;
}

static uint32_t run_integer(void)
{
    uint32_t x = 2463534242u, h = 0;
    for (int i = 0; i < 200000000; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        h = (h ^ x) * 16777619u;
    }
    return h;
}

static uint32_t run_float(void)
{
    double x = 0.5, y = 0.25, sum = 0;
    for (int i = 0; i < 50000000; i++) {
        double d = x * x + y * y + 0.01;
        x += 0.001 * y / d;
        y -= 0.001 * x / sqrt(d);
        sum += x - y;
    }
    return (uint32_t)(int64_t)(sum * 1000);
}

struct node
{
    struct node *next;
    uint32_t value[6];
};

static uint32_t run_memory(void)
{
    static struct node nodes[256];
    struct node *volatile start = nodes;
    uint32_t sum = 0;
    for (int i = 0; i < 256; i++) {
        nodes[i].next = &nodes[(i * 5 + 1) & 255];
        for (int j = 0; j < 6; j++) nodes[i].value[j] = i * j;
    }
    struct node *n = start;
    for (int i = 0; i < 100000000; i++) {
        n->value[1] += n->value[2];
        n->value[3] = n->value[1] ^ n->value[4];
        sum += n->value[3];
        n = n->next;
    }
    return sum;
}

static volatile LONG counter;

static DWORD WINAPI count(void *arg)
{
    for (int i = 0; i < 2000000; i++) InterlockedIncrement(&counter);
    return 0;
}

static uint32_t run_atomic(void)
{
    HANDLE threads[8];
    counter = 0;
    for (int i = 0; i < 8; i++) threads[i] = CreateThread(NULL, 0, count, NULL, 0, NULL);
    WaitForMultipleObjects(8, threads, TRUE, INFINITE);
    for (int i = 0; i < 8; i++) CloseHandle(threads[i]);
    return counter;
}

#define SLOTS 1024
static struct
{
    volatile uint32_t data, pad1[31], flag, pad2[31];
} slots[SLOTS];
static volatile LONG out_of_order;

/* Writes data, then flag, with plain stores; x86 promises that a reader seeing the flag sees the data. */
static DWORD WINAPI write_messages(void *arg)
{
    for (uint32_t round = 1; round <= 20000; round++)
        for (int i = 0; i < SLOTS; i++) {
            slots[i].data = round;
            slots[i].flag = round;
        }
    return 0;
}

static DWORD WINAPI read_messages(void *arg)
{
    for (;;)
        for (int i = SLOTS - 1; i >= 0; i--) {
            uint32_t flag = slots[i].flag, data = slots[i].data;
            if (data < flag) InterlockedIncrement(&out_of_order);
            if (i == 0 && flag == 20000) return 0;
        }
}

static uint32_t run_order(void)
{
    HANDLE threads[2];
    memset((void *)slots, 0, sizeof(slots));
    threads[0] = CreateThread(NULL, 0, read_messages, NULL, 0, NULL);
    threads[1] = CreateThread(NULL, 0, write_messages, NULL, 0, NULL);
    WaitForMultipleObjects(2, threads, TRUE, INFINITE);
    for (int i = 0; i < 2; i++) CloseHandle(threads[i]);
    return out_of_order;
}

static void measure(const char *name, uint32_t (*loop)(void))
{
    double best = 1e9;
    uint32_t check = 0;
    for (int i = 0; i < 3; i++) {
        double t = now();
        check = loop();
        t = now() - t;
        if (t < best) best = t;
    }
    printf("%-8s %7.3f s  check %08x\n", name, best, check);
    fflush(stdout);
}

int main(void)
{
    printf("%d-bit\n", (int)sizeof(void *) * 8);
    measure("integer", run_integer);
    measure("float", run_float);
    measure("memory", run_memory);
    measure("atomic", run_atomic);
    measure("order", run_order);
    printf(out_of_order ? "FAIL: %ld messages out of order\n" : "ok: every message in order\n", out_of_order);
    return out_of_order != 0;
}
