#include "cpu/exec/template-start.h"
#define instr sete

static void do_execute() {
    uint8_t value = (cpu.eflags.ZF == 1);
    OPERAND_W(op_dest, value);
    print_asm_template1();
}

make_instr_helper(rm)

#include "cpu/exec/template-end.h"