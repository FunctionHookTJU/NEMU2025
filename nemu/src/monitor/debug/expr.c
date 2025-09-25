#include "nemu.h"
#include "cpu/reg.h"
#include <elf.h>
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

#define DEBUG_EVAL 1
//#define DEBUG_EXPR 1
//#define DEBUG_FIND 1
//#define PAREN 1
// 将函数声明从uint32_t改为long以匹配实现
uint32_t expr(char *e, bool *success);
long eval(char* p, char* q);
extern long eval_token(int p, int q);
long eval_register(int p,int q);

bool is_unary_deref_op(char *op, char *p);
enum {
	NOTYPE = 256, 
	EQ = 257,/* == */
	ADD = '+',/* + */
	SUB = '-',/* - */
	MUL = '*',/* * */
	DIV = '/',/* / */
	LEF = '(',/* ( */
	RIG = ')',/* ) */
	MOD = '%',/* % */
	NUM = 260,/*数字*/
	HEXNUM = 261,/*十六进制数字*/
	IDENTIFIER = 262,/*标识符*/
    REGISTER = 263,/*寄存器*/
    NEQ = 264, /*!=*/
    AND = 265, /*&&*/
    OR =266, /*||*/
    NOT = 267, /*!*/
    POINTER = 268,
    NEG  = 269,
    variable = 270,
    
	/* TODO: Add more token types */

};

static struct rule {
	char *regex;/*规则，正则表达式*/
	int token_type;/*字符类型，在num中定义*/
} rules[] = {

	/* TODO: Add more rules.
	 * Pay attention to the precedence level of different rules.
	 */
	{" +",	NOTYPE},			// spaces
	{"==", EQ},				// equal
	{"!=", NEQ},  // 将此规则移到'!'规则之前
	{"!", NOT},   
	{"&&", AND},	/*&&*/
	{"||", OR},	/*||*/
	{"\\+", ADD},	/*转义字符*/    	// plus
	{"\\-",SUB},
	{"\\*",MUL},
	{"\\/",DIV},
	{"\\%",MOD},
	{"\\(",LEF},
	{"\\)",RIG},
	{"0[xX][0-9a-fA-F]+", HEXNUM},    // 十六进制数
	{"[0-9]+",NUM},				// 十进制数
	{"[a-zA-Z_][a-zA-Z0-9_]*", IDENTIFIER}, // 标识符
    {"\\$[a-zA-Z]+", REGISTER}, 
    {"!", NOT},	/*!*/
    {"\\*", POINTER},
    {"\\-", NEG},
    
    {"[a-zA-Z_]{1,31}",variable}                    //variable
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]) )

static regex_t re[NR_REGEX];

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
	int i;
	char error_msg[128];
	int ret;

	for(i = 0; i < NR_REGEX; i ++) {
		ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
		if(ret != 0) {
			regerror(ret, &re[i], error_msg, 128);
			Assert(ret == 0, "regex compilation failed: %s\n%s", error_msg, rules[i].regex);
		}
	}
}

typedef struct token {
	int type;
	char str[32];/*词源，即匹配到的字符串*/
} Token;/*运算符号可以不在str中记录，但是读取到的数字需要在str中记录*/

Token tokens[32];
int nr_token;/*计数器，表示当前已经解析出的有效标记数量*/

static bool make_token(char *e) {
    int position = 0;
    int i;
    regmatch_t pmatch;
    nr_token = 0;

    while(e[position] != '\0') {
        /* Try all rules one by one. */
        bool matched = false;
        for(i = 0; i < NR_REGEX; i ++) {
            if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
                char *substr_start = e + position;
                int substr_len = pmatch.rm_eo;
                
                // 跳过空字符串匹配，但保留空格规则
                if (substr_len == 0 && rules[i].token_type != NOTYPE) {
                    continue;  // 继续尝试下一个规则，而不是break
                }
     
                char *reg_p = e + position + 1;
                Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s", i, rules[i].regex, position, substr_len, substr_len, substr_start);

                /* 确定token类型 */
                int token_type = rules[i].token_type;
                
                /* 特殊处理：区分一元操作符和二元操作符 */
                if (token_type == SUB && (position == 0 || 
                    (nr_token > 0 && (tokens[nr_token-1].type == LEF || 
                    tokens[nr_token-1].type == ADD || tokens[nr_token-1].type == SUB || 
                    tokens[nr_token-1].type == MUL || tokens[nr_token-1].type == DIV || 
                    tokens[nr_token-1].type == MOD || tokens[nr_token-1].type == NOT || 
                    tokens[nr_token-1].type == NEG || tokens[nr_token-1].type == AND || 
                    tokens[nr_token-1].type == OR || tokens[nr_token-1].type == EQ || 
                    tokens[nr_token-1].type == NEQ)))) {
                    // 如果减号在表达式开头，或者前面是左括号或其他运算符，则作为一元负号
                    token_type = NEG;
                }
                
                else if (token_type == MUL && (position == 0 || 
                    (nr_token > 0 && (tokens[nr_token-1].type == LEF || 
                     tokens[nr_token-1].type == ADD || tokens[nr_token-1].type == SUB || 
                     tokens[nr_token-1].type == MUL || tokens[nr_token-1].type == DIV || 
                     tokens[nr_token-1].type == MOD || tokens[nr_token-1].type == NOT || 
                     tokens[nr_token-1].type == NEG || tokens[nr_token-1].type == AND || 
                     tokens[nr_token-1].type == OR || tokens[nr_token-1].type == EQ || 
                     tokens[nr_token-1].type == NEQ)))) {
                    // 如果乘号在表达式开头，或者前面是左括号或其他运算符，则作为指针解引用
                    token_type = POINTER;
                }
                
                /* 记录token - 无论token类型是否被修改为一元操作符，都需要记录 */
                if (token_type != NOTYPE) {
                    tokens[nr_token].type = token_type;
                    if (token_type == REGISTER) {
                        strncpy(tokens[nr_token].str, reg_p, substr_len - 1);
                        tokens[nr_token].str[substr_len - 1] = '\0';
                    } else {
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                    }
                    nr_token++;
                }
                
                position += substr_len;
                matched = true;
                break;
            }
        }
        
        // 如果没有匹配到任何规则，解析失败
        if (!matched) {
            printf("no match at position %d\n", position);
            return false;
        }
    }
    
    return true;
}

uint32_t expr(char *e, bool *success) {
    if (!make_token(e)) {
        *success = false;
        return 0;
    }

    long result = eval_token(0, nr_token - 1);
    if (result == -1) {
        *success = false;
        return 0;
    }
    *success = true;
    return result;
}
/*expr->eval_token->eval*/

bool check_parentheses(char* p, char* q);
char* find_dominate_op(char *p, char *q, int *op_type); 

char* find_dominate_op(char *p, char *q, int *op_type) {
    char *op = NULL;
    int min_prio = 1000000;
    int type = 0;
    char *c;
    int paren_count=0;
    // 从右到左扫描表达式字符串
    for(c = q; c >= p; c--) {
        if (*c == ')') {
            #ifdef PAREN
                printf(" check')'\n");
            #endif
            paren_count++;
        }
        else if (*c == '(') {
            #ifdef PAREN
                printf("  check'('\n");
            #endif
            paren_count--;
        }
        
        // 如果在括号内部，跳过当前字符
        if (paren_count != 0) {
            continue;
        }

        int prio = 1000000;
        /*一元负号处理*/
        if(*c == '-' && is_unary_deref_op(c,p)){
            prio = 5;
            type = NEG;
        }
        else if (*c == '+' || *c == '-') {
            prio = 2; // 加减法优先级低
            type = *c;
        }
        else if(*c == '!'){
            prio = 5;//非运算的优先级比指针解引用更高
            type = NOT;
        }
        else if (*c == '*' || *c == '/') {
            if (c == p || is_unary_deref_op(c, p)) {
                // 指针解引用操作符优先级高于乘法
                prio = 4; // 比乘除优先级更高
            } 
            else{
                prio = 3; 
            }// 乘除优先级
            type = *c;
        }
        else if (c > p && *c == '=' && *(c-1) == '=') {
            prio = 1; // == 优先级最低
            type = EQ;
        }
        //char *substr_start = e + position;
        else if(c > p && *c == '=' && *(c-1) == '!') {
            prio = 1;
            type = NEQ;
            op = c - 1;  // 固定返回'!'的位置
            c--;         // 必须保留c--跳过第二个字
        }
        else if (c > p && *c == '&' && *(c-1) == '&') {  // && 运算符
            prio = 0;  // 优先级高于 || 但低于 ==/!= 
            type = AND;
            c--;  // 跳过第二个 &
        }
        else if(c >p && *c == '|'&& *(c-1) == '|'){
            prio = -1;
            type = OR;
            c--;
        }
        
        //if(type ==0 ){
        //    return NULL;
        //}
        if(prio <= min_prio) {
            min_prio = prio;
            op = c;
            if (op_type != NULL) {
                *op_type = type;
            }
        }
    } 
    // 处理 == 操作符的特殊情况
    if (op != NULL && *op == '=' && op > p && *(op-1) == '=') {
        if (op_type != NULL) {
            *op_type = EQ;
        }
        return op; 
    }
    // 添加处理 != 操作符的特殊情况
    /*if (op != NULL && *op == '=' && op > p && *(op-1) == '!') {
        if (op_type != NULL) {
            *op_type = NEQ;
            type = 0;
        }
        return op; 
    }*/
    if(type ==0)return NULL;//没找到运算符就返回空指针
    return op;
}

long eval_token(int p, int q) {
    if (p > q) {
        printf("Invalid expression range\n");
        return -1;
    }

    if (p == q) {
        // 处理单个token的情况
        switch (tokens[p].type) {
            case NUM:
                return atol(tokens[p].str);
            case HEXNUM:
                return strtol(tokens[p].str, NULL, 16);
            case REGISTER:
                return eval_register(p, q);
            default:
                printf("Unexpected token type at position %d\n", p);
                return -1;
        }
    }

    // 检查是否被括号包围
    if (tokens[p].type == LEF && tokens[q].type == RIG) {
        // 验证括号是否匹配
        int count = 0;
        bool valid = true;
        int i;
        for (i = p; i <= q; i++) {
            if (tokens[i].type == LEF) count++;
            if (tokens[i].type == RIG) count--;
            if (count == 0 && i < q) {
                valid = false;
                break;
            }
            if (count < 0) {
                valid = false;
                break;
            }
        }
        if (valid && count == 0) {
            return eval_token(p + 1, q - 1);
        }
    }

    // 寻找主运算符
    int op_pos = -1;
    int min_priority = 10;
    int in_paren = 0;
    int i;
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

        int current_priority;
        switch (tokens[i].type) {
            case OR:
                current_priority = 1;
                break;
            case AND:
                current_priority = 2;
                break;
            case EQ:
            case NEQ:
                current_priority = 3;
                break;
            case ADD:
            case SUB:
                current_priority = 4;
                break;
            case MUL:
            case DIV:
                current_priority = 5;
                break;
            case NOT:
            case NEG:
            case POINTER:
                current_priority = 6;
                break;
            default:
                continue;
        }

        // 优先选择优先级低的运算符，如果优先级相同，选择最右边的
        if (current_priority <= min_priority) {
            min_priority = current_priority;
            op_pos = i;
        }
    }

    if (op_pos == -1) {
        printf("No operator found\n");
        return -1;
    }

    // 处理一元运算符
    if (tokens[op_pos].type == NOT || tokens[op_pos].type == NEG || tokens[op_pos].type == POINTER) {
        long val = eval_token(op_pos + 1, q);
        if (val == -1) return -1;

        switch (tokens[op_pos].type) {
            case NOT:
                return !val;
            case NEG:
                return -val;
            case POINTER:
                return hwaddr_read(val, 4);
        }
    }

    // 处理二元运算符
    long val1 = eval_token(p, op_pos - 1);
    if (val1 == -1) return -1;

    long val2 = eval_token(op_pos + 1, q);
    if (val2 == -1) return -1;

    switch (tokens[op_pos].type) {
        case ADD: return val1 + val2;
        case SUB: return val1 - val2;
        case MUL: return val1 * val2;
        case DIV:
            if (val2 == 0) {
                printf("Division by zero\n");
                return -1;
            }
            return val1 / val2;
        case EQ: return val1 == val2;
        case NEQ: return val1 != val2;
        case AND: return val1 && val2;
        case OR: return val1 || val2;
        default:
            printf("Unknown operator at position %d\n", op_pos);
            return -1;
    }
}


long eval_register(int p,int q){
    if(p==q && tokens[p].type == REGISTER){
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
    // 添加默认返回语句
    return -1;
}


// 修复 eval 函数中的子表达式范围检查逻辑
long eval(char* p, char* q) {
    // 基础检查：确保指针有效且 p <= q
    if (p == NULL || q == NULL || p > q) {
        #ifdef DEBUG_EVAL
            if(p == NULL)printf("p==NULL");
            else if (q==NULL)printf("q==NULL");
            else if (p>q)printf("p>q,%s > %s",p,q);
        #endif
        printf("invalid expression\n");
        return -1;
    }
    int global_left = 0;
    int max_depth = 0;
    char *c;
    for(c=p;c<=q;c++){ 
        if(*c=='('){
            global_left++;
            if (global_left > max_depth) max_depth = global_left;
        }
        else if(*c==')'){
            global_left--;
            if (global_left<0){
                printf("Global parentheses mismatch: closing bracket without matchin opening bracket at position %d\n", (int)(c - p));
                    return -1;
            }
        }
    }
    if(global_left!=0){
        printf("Global parentheses mismatch: %d more opening brackets than closing brackets\n", global_left);
        return -1;
    }
    else if (p == q) {
        // 处理单个字符的情况，确保是数字
        if (*p >= '0' && *p <= '9') {
            return *p - '0';
        }
        else {
            printf("Single character is not a number\n");
            return -1;
        }
    }
    else if (check_parentheses(p, q)) {
        /*两边都是括号就递归到括号内的表达式继续检查*/
        
        if (p + 1 > q - 1) {
            printf("Empty parentheses\n");
            return -1;
        }
        return eval(p + 1, q - 1);
    }
    else {/*没有括号而只有表达式时*/
        int op_type = 0;
        char* op = find_dominate_op(p, q, &op_type);
        if (op == NULL) {/*表达式中没有运算符时:*/
            // 将整个字符串转换为数字
            char temp[256];
            int len = q - p + 1;
            if (len >= sizeof(temp)) {
                printf("Number too long\n");
                return -1;
            }
            strncpy(temp, p, len);
            temp[len] = '\0';
            
            // 检查是十进制还是十六进制
            if (len >= 2 && temp[0] == '0' && (temp[1] == 'x' || temp[1] == 'X')) {
                return strtol(temp, NULL, 16);
            } 
            else {
                return atol(temp); // 改为atol以支持long类型
            }
        }
        // 确保左右子表达式范围有效
        if (op_type == NOT) {
            // 处理一元操作符情况（!和负数）
            if (op + 1 > q) {
                printf("Invalid right subexpression for unary operator %c\n", *op);
                return -1;
            }
            long right = eval(op + 1, q);
            if (right == -1) return -1;
            return right == 0 ? 1 : 0; // 使用明确的条件判断而不是直接的!操作符
        }
        else if (*op == '*' && is_unary_deref_op(op, p)) {
            // 处理一元操作符情况（指针解引用）
            if (op + 1 > q) {
                printf("Invalid right subexpression for unary operator at %s\n",c);
                return -1;
            }
            long right = eval(op + 1, q);//计算出后续表达式的值
            if (right == -1) return -1;
            return hwaddr_read(right, 4);//计算出地址，解引用，并读取4字节数据
        }
        else if (*op == '-' && is_unary_deref_op(op,p)){
            if (op + 1 > q) {
                printf("Invalid right subexpression for unary operator at %s\n",c);
                return -1;
            }
            long right = eval(op+1,q);
            return -(right);
        }
        else {
            // 处理二元操作符情况
            if (p > op - 1) {
                printf("Invalid left subexpression\n");
                return -1;
            }
            
            long left = eval(p, op - 1);
            long right = eval(op+1, q);
            
            if (left == -1 || right == -1) {
                return -1;
            }

            printf("%ld www %ld\n",left,right);

            switch (op_type) {
                case '+': 
                    printf("%ldADD%ld\n",left,right);
                    return left + right;
                case '-': return left - right;
                case '*': return left * right;
                case '/':
                    if (right == 0) {
                        printf("Division by zero\n");
                        return -1;
                    }
                    return left / right;
                case EQ:  
                    printf("%ldEQ%ld\n",left,right);
                    return left == right ;
                case NEQ: return left != right ;
                case AND: return (left && right) ? 1 : 0;
                case OR:  return (left || right) ? 1 : 0;
                default:
                    printf("Unknown operator\n");
                    return -1;
            }
        }
    }
}

// 4. 改进 check_parentheses 函数
bool check_parentheses(char* p, char* q) {
    if (p == NULL || q == NULL) {
        return false;
    }
    // 不是以括号开头和结尾的表达式，不需要检查括号匹配
    if (*p != '(' || *q != ')') {
        return false;
    } 
    int left = 0;
    char *expoint;
    for (expoint = p; expoint <= q; expoint++) {
        if (*expoint == '(') {
            left++;
        }
        else if (*expoint == ')') {
            left--;
            // 提前检测不匹配的右括号
            if (left < 0) {
                printf("Mismatched parentheses: extra closing bracket at position %d\n", (int)(expoint - p));
                return false;
            }
        }      
        // 检测是否在到达末尾前括号就已经匹配
        if(left == 0 && expoint != q) {
            printf("Mismatched parentheses: unbalanced brackets, early matching at position %d\n", (int)(expoint - p));
            return false;
        }
    }    
    // 检查左括号是否过多
    if (left != 0) {
        printf("Mismatched parentheses: %d more opening brackets than closing brackets\n", left);
        return false;
    }
    return true;
}

// 如果有expr函数，也需要修改其返回类型和内部调用
bool is_unary_deref_op(char *op, char *p) {
    return (op == p || 
            *(op-1) == '(' || 
            *(op-1) == '+' || 
            *(op-1) == '-' || 
            *(op-1) == '*' || 
            *(op-1) == '/' || 
            (op > p+1 && *(op-1) == '=' && (*(op-2) == '!' || *(op-2) == '=')) ||
            (op > p+1 && *(op-1) == '|' && *(op-2) == '|') || 
            (op > p+1 && *(op-1) == '&' && *(op-2) == '&') || 
            *(op-1) == '!');
}