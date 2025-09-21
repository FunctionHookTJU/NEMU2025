#include "cpu/exec/template-start.h"

#define instr je

static void do_execute() {
    int8_t offset = (int8_t)op_src->val;  // 确保符号扩展
    swaddr_t target = cpu.eip + 1 + DATA_BYTE + offset;

    // 调试打印
    printf("JE Debug: eip=0x%x, offset=0x%x (%d), target=0x%x, ZF=%d\n",
           cpu.eip, (uint8_t)offset, offset, target, cpu.eflags.ZF);

    print_asm("je %x", target);

    if (cpu.eflags.ZF == 1) {
        cpu.eip = target;
    } else {
        cpu.eip += 1 + DATA_BYTE;
    }
}

make_instr_helper(si)

#include "cpu/exec/template-end.h"
