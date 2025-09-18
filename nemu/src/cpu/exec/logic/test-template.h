#include "cpu/exec/template-start.h"

#define instr test
/*TEST指令对两个操作数执行按位与（AND）操作并设置标志位，但不保存结果*/
/*常用于非破坏性地测试某些位是否为1或寄存器是否为0。*/

static void do_execute() {
    DATA_TYPE result = op_dest->val & op_src->val;
    cpu.eflags.CF = 0;
    cpu.eflags.OF = 0;
    update_eflags_pf_zf_sf(result);
    print_asm_template2();
}

make_instr_helper(i2a)
make_instr_helper(i2rm)
make_instr_helper(r2rm)

#include "cpu/exec/template-end.h"

