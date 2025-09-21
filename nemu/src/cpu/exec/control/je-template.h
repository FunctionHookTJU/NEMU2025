#include "cpu/exec/template-start.h"

#define instr je

static void do_execute() {
    
}

make_instr_helper(si)

#include "cpu/exec/template-end.h"
