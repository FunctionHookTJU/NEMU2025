#include "cpu/exec/template-start.h"

#define instr je

static void do_execute() {
    // 计算跳转目标地址：当前eip + 指令长度 + 偏移值
    // DATA_BYTE 是操作数字节数，op_src->val 是偏移量（有符号）
    swaddr_t target = cpu.eip + 1 + DATA_BYTE + op_src->val;
    // 打印汇编格式，类似：je 10006d <main+0x58>
    print_asm("je %x", target);
    // 如果ZF=1，执行跳转
    if (cpu.eflags.ZF == 1) {
        cpu.eip = target;
    }
    else {
        // 不跳转时，eip正常前进（+指令长度）
        cpu.eip += 1 + DATA_BYTE;
    }
}

make_instr_helper(si)

#include "cpu/exec/template-end.h"
