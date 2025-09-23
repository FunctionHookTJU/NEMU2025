#include "nemu.h"
#include "cpu/reg.h"
/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h> 
#include <stdio.h>  
#include <limits.h> 
#include "common.h"
#include "memory/memory.h"

#define DEBUG_EXPR 0  // 调试开关

enum {
    NOTYPE = 256, 
    EQ = 257,        /* == */
    ADD = '+',       /* + */
    SUB = '-',       /* - */
    MUL = '*',       /* * */
    DIV = '/',       /* / */
    LEF = '(',       /* ( */
    RIG = ')',       /* ) */
    MOD = '%',       /* % */
    NUM = 260,       /* 十进制数字 */
    HEXNUM = 261,    /* 十六进制数字 */
    IDENTIFIER = 262,/* 标识符 */
    REGISTER = 263,  /* 寄存器 */
    NEQ = 264,       /* != */
    AND = 265,       /* && */
    OR = 266,        /* || */
    NOT = '!',       /* ! */
    POINTER = 268,   /* 指针解引用 */
    NEG = 269,       /* 负号 */
};

// 优先级表（数字越小优先级越低）
const int operator_priority[] = {
    [OR] = 1,
    [AND] = 2,
    [EQ] = 3, [NEQ] = 3,
    [ADD] = 4, [SUB] = 4,
    [MUL] = 5, [DIV] = 5, [MOD] = 5,
    [NOT] = 6, [NEG] = 6, [POINTER] = 6
};

static struct rule {
    char *regex;      /* 正则表达式规则 */
    int token_type;   /* 对应的词法单元类型 */
} rules[] = {
    {" +",      NOTYPE},          // 空格
    {"==",      EQ},              // 等于
    {"!=",      NEQ},             // 不等于
    {"&&",      AND},             // 逻辑与
    {"\\|\\|",  OR},              // 逻辑或
    {"\\+",     ADD},             // 加法
    {"\\-",     SUB},             // 减法
    {"\\*",     MUL},             // 乘法或指针解引用
    {"\\/",     DIV},             // 除法
    {"\\%",     MOD},             // 取模
    {"\\(",     LEF},             // 左括号
    {"\\)",     RIG},             // 右括号
    {"0[xX][0-9a-fA-F]+", HEXNUM},// 十六进制数
    {"[0-9]+",  NUM},             // 十进制数
    {"[a-zA-Z_][a-zA-Z0-9_]*", IDENTIFIER}, // 标识符
    {"\\$[a-zA-Z]+", REGISTER},   // 寄存器
    {"!",       NOT},             // 逻辑非
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]))
#define MAX_TOKENS 64  // 定义最大token数量

static regex_t re[NR_REGEX];

typedef struct token {
    int type;
    char str[32];  // 词源，存储匹配到的字符串
} Token;

Token tokens[MAX_TOKENS];
int nr_token;  // 当前已解析的有效token数量

// 函数声明
bool is_operator_context_unary(int token_type, int prev_token_type);
int find_main_operator(int p, int q);
long eval_token(int p, int q);
long eval_register(int p, int q);
uint32_t expr(char *e, bool *success);

/* 编译正则表达式 */
void init_regex() {
    int i;
    char error_msg[128];
    int ret;

    for(i = 0; i < NR_REGEX; i++) {
        ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
        if(ret != 0) {
            regerror(ret, &re[i], error_msg, 128);
            Assert(ret == 0, "regex compilation failed: %s\n%s", error_msg, rules[i].regex);
        }
    }
}

/* 判断是否为一元操作符上下文 */
bool is_operator_context_unary(int token_type, int prev_token_type) {
    if (token_type != SUB && token_type != MUL) {
        return false;
    }
    
    return prev_token_type == -1 || // 表达式开头
           prev_token_type == LEF || // 左括号后
           prev_token_type == ADD || prev_token_type == SUB || 
           prev_token_type == MUL || prev_token_type == DIV ||
           prev_token_type == MOD || prev_token_type == NOT || 
           prev_token_type == NEG || prev_token_type == AND || 
           prev_token_type == OR || prev_token_type == EQ || 
           prev_token_type == NEQ;
}

/* 词法分析：将表达式字符串解析为token序列 */
static bool make_token(char *e) {
    int position = 0;
    int i;
    regmatch_t pmatch;
    nr_token = 0;

    while(e[position] != '\0') {
        /* 尝试所有规则 */
        bool matched = false;
        for(i = 0; i < NR_REGEX; i++) {
            if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
                char *substr_start = e + position;
                int substr_len = pmatch.rm_eo;
                
                // 跳过空匹配
                if (substr_len == 0 && rules[i].token_type != NOTYPE) {
                    continue;
                }
     
                if (DEBUG_EXPR) {
                    printf("match rules[%d] = \"%s\" at position %d with len %d: %.*s\n", 
                        i, rules[i].regex, position, substr_len, substr_len, substr_start);
                }

                // 处理token
                int token_type = rules[i].token_type;
                
                // 根据上下文判断token类型
                if (token_type != NOTYPE) {
                    // 判断一元操作符
                    if (is_operator_context_unary(token_type, nr_token > 0 ? tokens[nr_token-1].type : -1)) {
                        switch (token_type) {
                            case SUB: token_type = NEG; break;
                            case MUL: token_type = POINTER; break;
                        }
                    }
                    
                    // 检查token数量上限
                    if (nr_token >= MAX_TOKENS) {
                        printf("Too many tokens (max %d)\n", MAX_TOKENS);
                        return false;
                    }
                    
                    tokens[nr_token].type = token_type;
                    
                    // 特殊处理寄存器名称
                    if (token_type == REGISTER) {
                        // 去掉$前缀
                        strncpy(tokens[nr_token].str, substr_start + 1, substr_len - 1);
                        tokens[nr_token].str[substr_len - 1] = '\0';
                    } 
                    else if (token_type == NUM || token_type == HEXNUM || token_type == IDENTIFIER) {
                        // 拷贝需要值的token
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                    } 
                    else {
                        // 对于操作符，也保存它的字符串表示（可能在调试时有用）
                        if (substr_len < sizeof(tokens[nr_token].str)) {
                            strncpy(tokens[nr_token].str, substr_start, substr_len);
                            tokens[nr_token].str[substr_len] = '\0';
                        }
                    }
                    
                    nr_token++;
                }
                
                position += substr_len;
                matched = true;
                break;
            }
        }
        
        if (!matched) {
            printf("Lexical analysis failed: No matching rule at position %d ('%c')\n", 
                   position, e[position]);
            return false;
        }
    }
    
    if (DEBUG_EXPR) {
        int i;
        printf("Tokenization completed: %d tokens found\n", nr_token);
        for (i = 0; i < nr_token; i++) {
            printf("Token %d: type=%d, str='%s'\n", i, tokens[i].type, tokens[i].str);
        }
    }
    
    return true;
}

/* 查找表达式中的主运算符 */
int find_main_operator(int p, int q) {
    int op_pos = -1;
    int min_priority = INT_MAX;
    int in_paren = 0;
    int i;
    
    // 从左到右扫描，找出最低优先级的运算符
    for (i = p; i <= q; i++) {
        if (tokens[i].type == LEF) {
            in_paren++;
            continue;
        }
        if (tokens[i].type == RIG) {
            in_paren--;
            continue;
        }
        if (in_paren > 0) continue;
        
        int token_type = tokens[i].type;
        
        // 检查是否为运算符
        if (token_type == ADD || token_type == SUB || 
            token_type == MUL || token_type == DIV || 
            token_type == MOD || token_type == EQ || 
            token_type == NEQ || token_type == AND || 
            token_type == OR || token_type == NOT || 
            token_type == NEG || token_type == POINTER) {
            
            // 跳过单目运算符的特殊处理
            if ((token_type == NOT || token_type == NEG || token_type == POINTER) && 
                (i == 0 || is_operator_context_unary(tokens[i-1].type, -1))) {
                // 这是一元运算符
                continue;  // 不考虑一元运算符作为切分点
            }
            
            // 获取优先级
            int prio;
            switch (token_type) {
                case OR:  prio = 1; break;
                case AND: prio = 2; break;
                case EQ:  
                case NEQ: prio = 3; break;
                case ADD: 
                case SUB: prio = 4; break;
                case MUL: 
                case DIV:
                case MOD: prio = 5; break;
                default:  prio = 6; break;  // 一元运算符优先级最高
            }
            
            // 优先选择优先级低的运算符
            if (prio < min_priority) {
                min_priority = prio;
                op_pos = i;
            }
        }
    }
    
    return op_pos;
}

/* 计算寄存器的值 */
long eval_register(int p, int q) {
    if (p == q && tokens[p].type == REGISTER) {
        char *reg_name = tokens[p].str;
        
        if (strcmp(reg_name, "eax") == 0) return cpu.eax;
        else if (strcmp(reg_name, "ecx") == 0) return cpu.ecx;
        else if (strcmp(reg_name, "edx") == 0) return cpu.edx;
        else if (strcmp(reg_name, "ebx") == 0) return cpu.ebx;
        else if (strcmp(reg_name, "esp") == 0) return cpu.esp;
        else if (strcmp(reg_name, "ebp") == 0) return cpu.ebp;
        else if (strcmp(reg_name, "esi") == 0) return cpu.esi;
        else if (strcmp(reg_name, "edi") == 0) return cpu.edi;
        else if (strcmp(reg_name, "eip") == 0) return cpu.eip;
        else {
            printf("Unknown register: %s\n", reg_name);
            return -1;
        }
    }
    
    printf("Invalid register expression\n");
    return -1;
}

/* 递归求解表达式的值 */
/* 递归求解表达式的值 */
long eval_token(int p, int q) {
    int i;
    
    if (DEBUG_EXPR) {
        printf("Evaluating expression from %d to %d: ", p, q);
        for (i = p; i <= q && i < nr_token; i++) {
            printf("%s ", tokens[i].str);
        }
        printf("\n");
    }
    
    // 基本检查
    if (p > q) {
        printf("Invalid expression range (p=%d, q=%d)\n", p, q);
        return -1;
    }

    // 处理单个token
    if (p == q) {
        switch (tokens[p].type) {
            case NUM:
                return atol(tokens[p].str);
            case HEXNUM:
                return strtol(tokens[p].str, NULL, 16);
            case REGISTER:
                return eval_register(p, q);
            default:
                printf("Unexpected token type at position %d: %d\n", p, tokens[p].type);
                return -1;
        }
    }

    // 处理一元运算符
    if (tokens[p].type == NOT || tokens[p].type == NEG || tokens[p].type == POINTER) {
        long val = eval_token(p + 1, q);
        if (val == -1) return -1;
        
        switch (tokens[p].type) {
            case NOT: return !val;
            case NEG: return -val;
            case POINTER: return hwaddr_read(val, 4);
            default: return -1; // 不应该到达这里
        }
    }

    // 检查是否为被括号完全包围的表达式
    if (tokens[p].type == LEF && tokens[q].type == RIG) {
        // 验证括号是否匹配
        int count = 1;  // 从1开始，因为已知p位置是左括号
        for (i = p + 1; i < q; i++) {
            if (tokens[i].type == LEF) count++;
            if (tokens[i].type == RIG) count--;
            if (count == 0) {
                // 找到了匹配p位置左括号的右括号，但不是最外层括号
                break;
            }
        }
        
        // 如果count为1，说明q位置的右括号正好匹配p位置的左括号
        if (count == 1) {
            return eval_token(p + 1, q - 1);
        }
    }

    // 查找主运算符
    int op_pos = find_main_operator(p, q);
    if (op_pos == -1) {
        printf("No valid operator found in expression from %d to %d\n", p, q);
        return -1;
    }
    
    if (DEBUG_EXPR) {
        printf("Main operator at position %d: %s (type %d)\n", 
               op_pos, tokens[op_pos].str, tokens[op_pos].type);
    }

    // 递归计算子表达式
    long left_val = 0, right_val = 0;  // 初始化为0以避免未初始化警告
    
    // 一元运算符特殊处理
    if (tokens[op_pos].type == NOT || tokens[op_pos].type == NEG || tokens[op_pos].type == POINTER) {
        if (op_pos != p) {
            // 如果一元运算符不在表达式开头，那么它应该作为二元表达式的一部分被处理
            left_val = eval_token(p, op_pos - 1);
            if (left_val == -1) return -1;
        }
        right_val = eval_token(op_pos + 1, q);
        if (right_val == -1) return -1;
        
        switch (tokens[op_pos].type) {
            case NOT: return !right_val;
            case NEG: return -right_val;
            case POINTER: return hwaddr_read(right_val, 4);
            default: return -1;  // 添加默认返回，确保函数不会继续执行
        }
    } else {
        // 二元运算符
        left_val = eval_token(p, op_pos - 1);
        if (left_val == -1) return -1;
        
        right_val = eval_token(op_pos + 1, q);
        if (right_val == -1) return -1;
    }
    
    // 根据运算符类型计算结果
    switch (tokens[op_pos].type) {
        case ADD:
            return left_val + right_val;
        case SUB:
            return left_val - right_val;
        case MUL:
            return left_val * right_val;
        case DIV:
            if (right_val == 0) {
                printf("Error: Division by zero\n");
                return -1;
            }
            return left_val / right_val;
        case MOD:
            if (right_val == 0) {
                printf("Error: Division by zero\n");
                return -1;
            }
            return left_val % right_val;
        case EQ:
            return left_val == right_val;
        case NEQ:
            return left_val != right_val;
        case AND:
            return left_val && right_val;
        case OR:
            return left_val || right_val;
        default:
            printf("Unknown operator type: %d\n", tokens[op_pos].type);
            return -1;
    }
}


/* 表达式求值的入口函数 */
uint32_t expr(char *e, bool *success) {
    // 初始化状态
    *success = false;
    
    // 检查输入
    if (e == NULL) {
        printf("Error: NULL expression string\n");
        return 0;
    }
    
    if (strlen(e) == 0) {
        printf("Error: Empty expression\n");
        return 0;
    }
    
    // 进行词法分析
    if (!make_token(e)) {
        printf("Error during tokenization\n");
        return 0;
    }
    
    // 检查是否有有效的token
    if (nr_token == 0) {
        printf("Error: No valid tokens found\n");
        return 0;
    }
    
    // 计算表达式的值
    long result = eval_token(0, nr_token - 1);
    if (result == -1) {
        printf("Error during expression evaluation\n");
        return 0;
    }
    
    // 设置成功标志
    *success = true;
    return (uint32_t)result;
}

/* 特殊处理一元操作符情况 */
bool is_unary_operator(int token_type) {
    return token_type == NOT || token_type == NEG || token_type == POINTER;
}

/* 为单步调试和测试提供的辅助函数 */
void print_tokens() {
    int i;
    printf("Total tokens: %d\n", nr_token);
    for (i = 0; i < nr_token; i++) {
        printf("Token[%d]: type=%d, str='%s'\n", i, tokens[i].type, tokens[i].str);
    }
}

/* 测试表达式解析的辅助函数 */
bool test_expr(char *expr_str, uint32_t expected_value) {
    bool success = false;
    uint32_t result = expr(expr_str, &success);
    
    if (!success) {
        printf("Test failed: Expression '%s' evaluation failed\n", expr_str);
        return false;
    }
    
    if (result != expected_value) {
        printf("Test failed: Expression '%s' = %u (expected %u)\n", 
               expr_str, result, expected_value);
        return false;
    }
    
    printf("Test passed: Expression '%s' = %u\n", expr_str, result);
    return true;
}

/* 打印表达式的抽象语法树（用于调试）*/
void print_expr_tree(int p, int q, int indent) {
    int i;
    
    if (p > q) return;
    
    // 打印缩进
    for (i = 0; i < indent; i++) {
        printf("  ");
    }
    
    // 单个token情况
    if (p == q) {
        printf("Value: %s (type=%d)\n", tokens[p].str, tokens[p].type);
        return;
    }
    
    // 被括号包围的表达式
    if (tokens[p].type == LEF && tokens[q].type == RIG) {
        // 检查是否真的完全被括号包围
        int count = 0;
        bool valid = true;
        for (i = p; i <= q; i++) {
            if (tokens[i].type == LEF) count++;
            if (tokens[i].type == RIG) count--;
            if (count == 0 && i < q) {
                valid = false;
                break;
            }
        }
        
        if (valid) {
            printf("( ... )\n");
            print_expr_tree(p + 1, q - 1, indent + 1);
            return;
        }
    }
    
    // 查找主运算符
    int op_pos = find_main_operator(p, q);
    if (op_pos == -1) {
        printf("Invalid expression\n");
        return;
    }
    
    // 打印操作符
    printf("Op: %s (type=%d)\n", tokens[op_pos].str, tokens[op_pos].type);
    
    // 一元操作符只有右子表达式
    if (is_unary_operator(tokens[op_pos].type)) {
        print_expr_tree(op_pos + 1, q, indent + 1);
    } else {
        // 打印左子表达式
        for (i = 0; i < indent + 1; i++) {
            printf("  ");
        }
        printf("Left: ");
        print_expr_tree(p, op_pos - 1, indent + 2);
        
        // 打印右子表达式
        for (i = 0; i < indent + 1; i++) {
            printf("  ");
        }
        printf("Right: ");
        print_expr_tree(op_pos + 1, q, indent + 2);
    }
}
