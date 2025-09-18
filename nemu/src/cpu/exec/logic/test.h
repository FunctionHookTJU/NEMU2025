#ifndef __CPU_EXEC_LOGIC_TEST_H__
#define __CPU_EXEC_LOGIC_TEST_H__
#include "cpu/exec/helper.h"

make_helper(test_i2a_b);
make_helper(test_i2rm_b);
make_helper(test_r2rm_b);

make_helper(test_i2a_w);
make_helper(test_i2rm_w);
make_helper(test_r2rm_w);

make_helper(test_i2a_l);
make_helper(test_i2rm_l);
make_helper(test_r2rm_l);

/* for instruction encoding overloading */
make_helper_v(test_i2a);
make_helper_v(test_i2rm);
make_helper_v(test_r2rm);

#endif
