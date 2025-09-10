#include "nemu.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>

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
int nr_token;

static bool make_token(char *e) {
	int position = 0;
	int i;
	regmatch_t pmatch;
	
	nr_token = 0;

	while(e[position] != '\0') {
		/* Try all rules one by one. */
		for(i = 0; i < NR_REGEX; i ++) {
			if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
				char *substr_start = e + position;
				int substr_len = pmatch.rm_eo;

				Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s", i, rules[i].regex, position, substr_len, substr_len, substr_start);
				position += substr_len;

				/* TODO: Now a new token is recognized with rules[i]. Add codes
				 * to record the token in the array `tokens'. For certain types
				 * of tokens, some extra actions should be performed.此处添加新的类型
				 */

				switch(rules[i].token_type) {
					default: panic("please implement me");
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

	/* TODO: Insert codes to evaluate the expression. */
	panic("please implement me");
	return 0;
}

int eval(char*p,char *q){
	if(p>q){
		printf("invalid expression");
		return -1;
	}
	else if (p==q){
		return atoi(p);
	}
	else if(check_parentheses(p,q)){
		return eval(p+1,q-1);
	}
	else{
		char op_type;
		char* op = find_dominate_op(p,q,&op_type);
	}

}
// 此函数用于检查从 p 到 q 的表达式是否被一对合法的括号包裹。不仅要检查首尾是否是括号，还要检查括号是否匹配
static bool check_parentheses(char*p,char *q){
    if (*p != '(' || *q != ')') {
        return false;
    }
    int left =0,right =0;
	char *expoint;
	for(expoint = p; expoint < q; expoint++){
		if(*expoint=='('){
			left++;
		}
		else if(*expoint==')'){
			right++;
		}
	}
    return (left == right);
}
static char* find_dominate_op(char *p,char *q,char *op_type){

}