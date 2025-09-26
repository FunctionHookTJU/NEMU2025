#include "nemu.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>
#include <elf.h>

extern Elf32_Sym *symtab;
extern int nr_symtab_entry;
extern char *strtab;


enum {
	NOTYPE = 256, EQ, NOTEQ, AND, OR, DEC, HEX, REG, BITAND, BITOR, BITXOR, VAR, NOP, DER, NEG

	/* TODO: Add more token types */

};

static struct rule {
	char *regex;
	int token_type;
} rules[] = {

	/* TODO: Add more rules.
	 * Pay attention to the precedence level of different rules.
	 */

	{" +",	NOTYPE},				// spaces
	{"\\+", '+'},					// plus
	{"==", EQ},					// equa
	{"-", '-'},					//minus
	{"\\*", '*'},					//star
	{"/", '/'},					//div
	{"!=", NOTEQ},					//not eq
	{"&&", AND},					//and
	{"\\|\\|", OR},					//or
	{"!", '!'},					//not
	{"\\(", '('},					//lb
	{"\\)", ')'},					//rb
	{"0[xX][0-9a-zA-Z]+", HEX},			//hex
	{"[0-9]+", DEC},				//dec
	{"\\$[a-z]{2,3}", REG},				//reg
	{"&", BITAND},					//bit and
	{"\\|", BITOR},					//bit or
	{"\\^", BITXOR},				//bit xor
	{"[a-zA-Z_][a-zA-Z_0-9]*", VAR},		//variable
	{"==", EQ}						// equal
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
	char str[32];
} Token;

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
				 * of tokens, some extra actions should be performed.
				 */

				switch(rules[i].token_type) {
//<<<<<<< HEAD
					case NOTYPE: break;
					default:
						tokens[nr_token].type = rules[i].token_type;
						strncpy(tokens[nr_token].str, e + position - substr_len, substr_len);
						tokens[nr_token].str[substr_len]='\0';
						nr_token++;
					//panic("please implement me");
//=======
					//default: panic("please implement me");
//>>>>>>> 25df8c427461cfec66f088d7c7a269094dbde5e5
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

//<<<<<<< HEAD
bool check_parenthess(int p, int q, bool *success){
	if(tokens[p].type!='('||tokens[q].type!=')') return false;
	
	int cnt = 0;
	int i = 0;
	for(i = p; i<= q; i++){
		if(tokens[i].type == '(') cnt++;
		else if(tokens[i].type == ')'){
			cnt--;
			if(cnt < 0){
			*success = false;
			return false;
			}
			if(cnt == 0 && i != q) return false;
		}
	}
	if(cnt != 0) { *success = false;  return false;}
	return true;
}

int getPriority(int type){
	switch (type){
	case NOTEQ: return 0;
	case EQ: return 0;
	case OR: return 1;
	case AND: return 2;
	case BITOR: return 3;
	case BITXOR: return 4;
	case BITAND: return 4;
	case '+': return 5;
	case '-': return 5;
	case '*': return 6;
	case '/': return 6;
	case '!': return 7;
	case DER: return 7;
	case NEG: return 7;
	
	default: return NOP;
	}
}

int dominant_operator(int p, int q){
	int i, pos = 0;
	int minn = 0x3f3f3f3f, lp = 0, rp = 0;
	for(i = p; i <= q; i++){
		if(tokens[i].type==DEC||tokens[i].type==HEX||tokens[i].type==REG) continue;
		if(tokens[i].type == '('){
			lp++;
			continue;
		}
		if(tokens[i].type == ')'){
			rp++;
			continue;
		}
		if(lp > rp) continue;
		else{
			if(getPriority(tokens[i].type) < minn){
				minn = getPriority(tokens[i].type);
				pos = i;
			}
		}
	}
	return pos;
}

bool judge(char* s1, char* s2){
	uint32_t len1 = strlen(s1);
	uint32_t len2 = strlen(s2);
	if(len1 != len2 || len1 == 0) return false;
	int i = 0;
	for(i = 0; i< len1; i++){
		if(*(s1 + i) != *(s2 + i))
			return false;
	}
	return true;
}

uint32_t eval(int p, int q, bool *success){
	if(p > q) {
		*success = false;
		return 0;
	}
	else if(p == q){
		uint32_t value = 0, i = 0;
		if(tokens[p].type==HEX){
			for (i = 2; i < strlen(tokens[p].str); i++){
				int num = 0;
				char ch = tokens[p].str[i];
				if(ch<='f'&&ch>='a') num = ch - 'a' + 10;
				else if(ch<='F'&&ch>='A') num = ch - 'A' + 10;
				else num = ch - '0';
				value = value * 16 + num;
			}
		}
		else if(tokens[p].type==DEC){
			for(i=0;i<strlen(tokens[p].str);i++){
				char ch = tokens[p].str[i];
				value = value * 10 + ch - '0';
			}
		}
		else if(tokens[p].type == VAR){
			value = 0;
			for(i = 0; i < nr_symtab_entry; i++){
				if(judge(tokens[p].str, strtab + symtab[i].st_name)){
					if(symtab[i].st_info == 17)
						value = symtab[i].st_value;
					break;
				}
			}
			if(value == 0){
				*success = false;
				return 0;
			}
		}
		else if(tokens[p].type == REG){
			if(strcmp(tokens[p].str+1,"eax")==0) value = cpu.eax;
			else if(strcmp(tokens[p].str+1,"ecx")==0) value = cpu.ecx;
			else if(strcmp(tokens[p].str+1,"edx")==0) value = cpu.edx;
			else if(strcmp(tokens[p].str+1,"ebx")==0) value = cpu.ebx;
			else if(strcmp(tokens[p].str+1,"esp")==0) value = cpu.esp;
			else if(strcmp(tokens[p].str+1,"ebp")==0) value = cpu.ebp;
			else if(strcmp(tokens[p].str+1,"esi")==0) value = cpu.esi;
			else if(strcmp(tokens[p].str+1,"edi")==0) value = cpu.edi;
			else if(strcmp(tokens[p].str+1,"eip")==0) value = cpu.eip;
			else{
				*success = false;
				return 0;
			}
		}
		else{
			*success = false;
			return 0;
		}
		return value;
	}
	else if(check_parenthess(p, q, success)){
		return eval(p + 1,q - 1,success);
	}
	else if(*success == false){
		printf("wrong expression!\n");
		return 0;
	}
	else{
		int op = dominant_operator(p,q);
		if(op > p){
			int val1 = eval(p, op - 1, success);
			int val2 = eval(op + 1, q, success);
			switch(tokens[op].type){
				case '+': return val1 + val2;
				case '-': return val1 - val2;
				case '*': return val1 * val2;
				case '/': return val1 / val2;
				case EQ: return val1 == val2;
				case NOTEQ: return val1 != val2;
				case AND: return val1 && val2;
				case OR: return val1 || val2;
				case BITAND: return val1 & val2;
				case BITOR: return val1 | val2;
				case BITXOR: return val1 ^ val2;
				default: assert(0);
			}
		}
		else if(op == p){
			uint32_t val2 = eval(op + 1, q, success);
			switch (tokens[op].type){
			case NEG: return -1*val2;
			case DER: return lnaddr_read(val2, 4);
			case '!': return !(val2);
			default: assert(0);
			}
		}/*必做任务四，一个比较稳定的版本*/
		else{
			printf("wrong expressiong!\n");
			*success = false;
			return 0;
		}
	}
	*success = false;
	printf("wrong expression!\n");
	return 0;
}

uint32_t expr(char *e, bool *success) {
	if(!make_token(e)) {
		*success = false;
		return 0;
	}

	/* TODO: Insert codes to evaluate the expression. */
	int i = 0;
	for(i = 0; i < nr_token; i++){
		if(tokens[i].type == '-' && (i == 0 || (tokens[i -1].type != DEC && tokens[i - 1].type != REG && tokens[i - 1].type != 
		HEX && tokens[i - 1].type != ')' && tokens[i - 1].type != VAR))) tokens[i].type = NEG;
		else if(tokens[i].type == '*' && (i == 0 || (tokens[i -1].type != DEC && tokens[i - 1].type != REG && tokens[i - 1].type != 
		HEX && tokens[i - 1].type != ')' && tokens[i - 1].type != VAR))) tokens[i].type = DER;
	}
	bool success_expression = true;
	uint32_t res = eval(0, nr_token - 1, &success_expression);
	if(success_expression){
		*success = true;
		return res;
	}
	//panic("please implement me");
	panic("please implement me");
	return 0;
}

