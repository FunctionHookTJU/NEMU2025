#include "cpu/exec/template-start.h"

#define instr je

static void do_execute() {
    // 正确的跳转目标地址计算
    // 相对跳转是相对于下一条指令的地址
    swaddr_t next_eip = cpu.eip + 1 + DATA_BYTE;  // 下一条指令地址
    swaddr_t target = next_eip + (int8_t)op_src->val;  // 跳转目标
    
    // 调试打印
    printf("JE Debug: eip=0x%x, next_eip=0x%x, offset=0x%x (%d), target=0x%x, ZF=%d\n",
           cpu.eip, next_eip, (uint8_t)op_src->val, (int8_t)op_src->val, target, cpu.eflags.ZF);

    print_asm("je %x", target);

    if (cpu.eflags.ZF == 1) {
        cpu.eip = target;  // 跳转
    } else {
        cpu.eip = next_eip;  // 不跳转，正常执行下一条指令
    }
}

make_instr_helper(si)

#include "cpu/exec/template-end.h"
