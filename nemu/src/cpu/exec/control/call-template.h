#include "cpu/exec/template-start.h"

#define instr call

make_helper(concat(call_i_, SUFFIX)) {/*CALL的立即数寻址*/
	int len = concat(decode_i_, SUFFIX)(eip + 1); //计算指令长度（包括操作码）
	reg_l(R_ESP) -= DATA_BYTE; //esp - 4 (push)栈指针减去数据大小（为返回地址分配空间）
	MEM_W(reg_l(R_ESP), cpu.eip + len + 1); //将下一条指令的地址压入栈中
	cpu.eip += (DATA_TYPE_S)op_src->val; //通过加上立即数操作数的值来修改eip跳转到目标函数
	print_asm("call: 0x%x", cpu.eip + len + 1); //打印指令的汇编表示
	return len + 1; //返回总指令长度（操作码+操作数）
}

make_helper(concat(call_rm_, SUFFIX)) {/*CALL的R/M寻址*/
	int len = concat(decode_rm_, SUFFIX)(eip + 1);
	reg_l(R_ESP) -= DATA_BYTE;
	MEM_W(reg_l(R_ESP), cpu.eip + len + 1);
	cpu.eip = (DATA_TYPE_S)op_src->val - len - 1;//直接将操作数的值赋给EIP，再减去指令长度
	print_asm("call: %s", op_src->str);//打印指令时使用操作数的字符串表示，而不是直接的地址值
	return len + 1;
}

#include "cpu/exec/template-end.h"
