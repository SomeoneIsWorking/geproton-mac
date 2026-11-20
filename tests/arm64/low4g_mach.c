#include <stdio.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
int main(void){
    mach_vm_address_t a = 0x10000000;
    kern_return_t kr = mach_vm_allocate(mach_task_self(), &a, 0x10000, VM_FLAGS_FIXED);
    printf("mach_vm_allocate fixed 0x10000000: %s\n", mach_error_string(kr));
    a = 0x10000;
    kr = mach_vm_map(mach_task_self(), &a, 0x10000, 0, VM_FLAGS_FIXED, MEMORY_OBJECT_NULL, 0, FALSE, VM_PROT_DEFAULT, VM_PROT_ALL, VM_INHERIT_DEFAULT);
    printf("mach_vm_map fixed 0x10000: %s\n", mach_error_string(kr));
    return 0;
}
