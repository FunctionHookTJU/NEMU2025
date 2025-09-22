#include "cpu/exec/template-start.h"

#define instr int

// 简单的系统调用处理函数实现
static uint32_t syscall_handler(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    printf("System call invoked: eax=0x%x, ebx=0x%x, ecx=0x%x, edx=0x%x\n", 
           eax, ebx, ecx, edx);
    // 暂时返回0，表示系统调用执行成功
    return 0;
}

make_helper(concat(int_, SUFFIX)) {
    uint8_t int_no = instr_fetch(cpu.eip + 1, 1);
    print_asm("int $0x%x", int_no);

    if (int_no == 0x80) {
        cpu.eax = syscall_handler(cpu.eax, cpu.ebx, cpu.ecx, cpu.edx);
    } else {
        printf("INT %#x executed, but handler not implemented\n", int_no);
    }
    
    return 2; // 通常int指令长度为2
}

#include "cpu/exec/template-end.h"
