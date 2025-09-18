#ifndef __TEST_H__
#define __TEST_H__

#include "cpu/exec/helper.h"

// TEST指令函数声明 - 字节操作 (8位)
make_helper(test_i2a_b);
make_helper(test_i2rm_b);
make_helper(test_r2rm_b);

// TEST指令函数声明 - 操作数大小重载版本
make_helper(test_i2a_v);
make_helper(test_i2rm_v);
make_helper(test_r2rm_v);

#endif // __TEST_H__
