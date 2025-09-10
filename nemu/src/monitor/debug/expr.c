#include "nemu.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h>  // 添加stdlib.h用于atoi函数
#include <stdio.h>   // 添加stdio.h用于printf函数
#include <limits.h>  // 添加limits.h用于INT_MAX

uint32_t expr(char *e, bool *success);
int eval(char* p, char* q);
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
	/* TODO: Add more token types */

};

static struct rule {
	char *regex;/*规则，正则表达式*/
	int token_type;/*字符类型，在num中定义*/
} rules[] = {

	/* TODO: Add more rules.
	 * Pay attention to the precedence level of different rules.
	 */
	{" +",	NOTYPE},				// spaces
	{"\\+", ADD},	/*转义字符*/   	// plus
	{"==", EQ},					// equal
	{"\\-",SUB},
	{"\\*",MUL},
	{"\\/",DIV},
	{"\\%",MOD},
	{"\\(",LEF},
	{"\\)",RIG},
	{"0[xX][0-9a-fA-F]+", HEXNUM},    // 十六进制数
	{"[0-9]+",NUM},					// 十进制数
	{"[a-zA-Z_][a-zA-Z0-9_]*", IDENTIFIER}, // 标识符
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
		for(i = 0; i < NR_REGEX; i ++) {/*NR_REGEX表示规则的数量*/
			if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
				char *substr_start = e + position;
				int substr_len = pmatch.rm_eo;

				Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s", i, rules[i].regex, position, substr_len, substr_len, substr_start);
				position += substr_len;

				/* TODO: Now a new token is recognized with rules[i]. Add codes
				 * to record the token in the array `tokens'. For certain types
				 * of tokens, some extra actions should be performed.此处添加新的类型
				 */
 				if (nr_token >= sizeof(tokens)/sizeof(tokens[0])) {
                    printf("Too many tokens");
                    return false;
                }
                
                // 为当前token设置类型
                tokens[nr_token].type = rules[i].token_type;
                if (rules[i].token_type != NOTYPE) {
                    // 确保不超过str数组的大小
				int copy_len = (substr_len < sizeof(tokens[nr_token].str) - 1) ? substr_len : (sizeof(tokens[nr_token].str) - 1);
                    strncpy(tokens[nr_token].str, substr_start, copy_len);
                    tokens[nr_token].str[copy_len] = '\0'; // 确保字符串结束符
                }                
                // 特殊处理：如果是NOTYPE类型（如空格），不增加token计数
                if (rules[i].token_type != NOTYPE) {
                    nr_token++;
                }
                
                break;
			}
		}

		if(i == NR_REGEX) {
			printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
			return false;
		}
	}

	return true; 
}

uint32_t expr(char *e, bool *success) {
	if(!make_token(e)) {
		*success = false;
		return 0;
	}

	/* TODO: 插入用于计算表达式的代码。 */
	char expr_str[256]= {0};
	int pos =0;
	int i;
	for (i = 0; i < nr_token; i++){
		if(tokens[i].type!=NOTYPE){
			strcpy(expr_str + pos, tokens[i].str);
			pos+= strlen(tokens[i].str);
		}
	}
	int result = eval(expr_str,expr_str + strlen(expr_str) -1);
	if(result == -1){
		*success =false;
		return 0;
	}
	*success=true;
	return 0;
}

// 在eval函数之前添加函数声明
static bool check_parentheses(char* p, char* q);
static char* find_dominate_op(char *p, char *q, char *op_type);

// 修复eval函数的实现
int eval(char* p, char* q) {
    if (p > q) {
        printf("invalid expression");
        return -1;
    }
    else if (p == q) {
        return atoi(p);
    }
    else if (check_parentheses(p, q)) {
        return eval(p + 1, q - 1);
    }
    else {
        char op_type;
        char* op = find_dominate_op(p, q, &op_type);
        
        if (op == NULL) {
            return atoi(p);
        }
        int left_val = eval(p, op - 1);
        int right_val = eval(op + 1, q);
        
        switch (op_type) {
            case '+':
                return left_val + right_val;
            case '-':
                return left_val - right_val;
            case '*':
                return left_val * right_val;
            case '/':
                if (right_val == 0) {
                    printf("Division by zero");
                    return -1;
                }
                return left_val / right_val;
            case '%':
                if (right_val == 0) {
                    printf("Modulo by zero");
                    return -1;
                }
                return left_val % right_val;
            default:
                printf("Unknown operator: %c", op_type);
                return -1;
        }
    }
}

// 修复check_parentheses函数（移除static关键字，因为前面已声明）
bool check_parentheses(char* p, char* q) {
    if (*p != '(' || *q != ')') {
        return false;
    }
    int left = 0, right = 0;
    char *expoint;
    for (expoint = p; expoint < q; expoint++) {
        if (*expoint == '(') {
            left++;
        }
        else if (*expoint == ')') {
            right++;
        }
    }
    return (left == right);
}

// 修复find_dominate_op函数（移除static关键字，因为前面已声明）
char* find_dominate_op(char *p, char *q, char *op_type) {
    char *dom_op = NULL;
    int min_priority = INT_MAX;
    char *current = p;
    
    // 使用limits.h中的INT_MAX，移除重复定义
    #define PRIORITY_ADD_SUB 1    // +, -
    #define PRIORITY_MUL_DIV_MOD 2 // *, /, %
    
    while (current < q) {
        if (*current == ' ') {
            current++;
            continue;
        }
        
        int priority = INT_MAX;
        
        switch (*current) {
            case '+':
            case '-':
                priority = PRIORITY_ADD_SUB;
                break;
            case '*':
            case '/':
            case '%':
                priority = PRIORITY_MUL_DIV_MOD;
                break;
        }
        if (priority <= min_priority) {
            min_priority = priority;
            dom_op = current;
        }
        
        current++;
    }
    
    if (dom_op != NULL && op_type != NULL) {
        *op_type = *dom_op;
    }
    
    return dom_op;
}