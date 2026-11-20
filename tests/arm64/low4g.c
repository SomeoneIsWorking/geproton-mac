#include <stdio.h>
#include <sys/mman.h>
int main(void){
    unsigned long addrs[] = {0x10000, 0x400000, 0x10000000, 0x7ff00000, 0xff000000};
    for (int i = 0; i < 5; i++) {
        void *p = mmap((void*)addrs[i], 0x10000, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANON|MAP_FIXED, -1, 0);
        printf("%#lx -> %s\n", addrs[i], p == MAP_FAILED ? "failed" : (p == (void*)addrs[i] ? "mapped" : "elsewhere"));
    }
    return 0;
}
