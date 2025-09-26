#include "monitor/monitor.h"
#include "monitor/expr.h"
#include "monitor/watchpoint.h"
#include "nemu.h"

// 添加缺失的头文件和外部变量声明
extern int nr_symtab_entry;
extern uint8_t *strtab;

typedef struct { 
  uint32_t st_name; 
  uint32_t st_value; 
  uint32_t st_size; 
  uint8_t st_info; 
  uint8_t st_other; 
  uint16_t st_shndx; 
} Elf32_Sym;

extern Elf32_Sym *symtab;
#define STT_FUNC 2

#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>


void cpu_exec(uint32_t);

/* We use the `readline' library to provide more flexibility to read from stdin. */
char* rl_gets() {
	static char *line_read = NULL;

	if (line_read) {
		free(line_read);
		line_read = NULL;
	}

	line_read = readline("(nemu) ");

	if (line_read && *line_read) {
		add_history(line_read);
	}

	return line_read;
}
typedef struct {/*这个结构体中的每一个成员都需要通过swaddr_read()来读取*/
	swaddr_t prev_ebp;/*表示的地址是用户程序的地址*/
	swaddr_t ret_addr;
	uint32_t args[4];
}PartOfStackFrame;

static int cmd_c(char *args) {
	cpu_exec(-1);
	return 0;
}

static int cmd_q(char *args) {
	return -1;
}
static int cmd_si(char *args) {
	char *arg=(strtok(args," "));
	int n=1;
	if(arg != NULL){
		n=atoi(arg++);
    	if(n<=0)n=1;
	}
	cpu_exec(n);
    return 0;
}
static int cmd_d(char *args);
static int cmd_w(char *args);
static int cmd_help(char *args);

static int cmd_info(char *args);

static int cmd_x(char *args);
static int cmd_Usami(char *args){
	printf("朋友，我喜欢你\n");
	return 0;
}
static int cmd_p(char *args);
static int cmd_bt(char *args);
static struct {
	char *name;
	char *description;
	int (*handler) (char *);/*接受参数是字符串，返回值是整形的函数*/
} cmd_table [] = {/*系统中的命令就在这里，*/
	{ "help", "Display informations about all supported commands", cmd_help },
	{ "c", "Continue the execution of the program", cmd_c },
	{ "q", "Exit NEMU", cmd_q },
	{ "si", "Execute one instruction and stop", cmd_si },
	{ "info","Display valudes of all registers",cmd_info},
	{ "x","Display memory",cmd_x},
	{ "Usami","彩蛋",cmd_Usami},
	{ "p","Evaluate the expression.",cmd_p},
	{ "w","Create a watch point at an address",cmd_w},
	{ "d","Delete a watch point",cmd_d},
	{ "bt","Print stack frame chain information",cmd_bt},
	/* TODO: Add more commands在此处添加更多自定义的命令！*/

};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

static int cmd_help(char *args) {
	/* extract the first argument */
	char *arg = strtok(NULL, " ");
	int i;

	if(arg == NULL) {
		/* no argument given */
		for(i = 0; i < NR_CMD; i ++) {
			printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
		}
	}
	else {
		for(i = 0; i < NR_CMD; i ++) {
			if(strcmp(arg, cmd_table[i].name) == 0) {
				printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
				return 0;
			}
		}
		printf("Unknown command '%s'\n", arg);
	}
	return 0;
}

void ui_mainloop() {
	while(1) {
		char *str = rl_gets();
		char *str_end = str + strlen(str);

		/* extract the first token as the command */
		char *cmd = strtok(str, " ");
		if(cmd == NULL) { continue; }

		/* treat the remaining string as the arguments,
		 * which may need further parsing
		 */
		char *args = cmd + strlen(cmd) + 1;
		if(args >= str_end) {
			args = NULL;
		}

#ifdef HAS_DEVICE
		extern void sdl_clear_event_queue(void);
		sdl_clear_event_queue();
#endif

		int i;
		for(i = 0; i < NR_CMD; i ++) {
			if(strcmp(cmd, cmd_table[i].name) == 0) {
				if(cmd_table[i].handler(args) < 0) { return; }
				break;
			}
		}

		if(i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
	}
}

// 若 prinf_reg 仅在当前文件中使用，添加 static 限定可以避免命名冲突，提高代码封装性
static void print_reg(){
	printf("eax (0x%08x) ",cpu.eax);
	printf("ecx (0x%08x) ",cpu.ecx);
	printf("edx (0x%08x) ",cpu.edx);
	printf("ebx (0x%08x)\n",cpu.ebx);
	printf("esp (0x%08x) ",cpu.esp);
	printf("ebp (0x%08x) ",cpu.ebp);
	printf("esi (0x%08x) ",cpu.esi);
	printf("edi (0x%08x) ",cpu.edi);
	printf("eip (0x%08x)\n",cpu.eip);
	return;
}

static int cmd_info(char *args){
	char *arg = strtok(args," ");
	if (arg==NULL||strcmp(arg,"r")==0){/*密码的 引号没对齐都不给我报错*/
		print_reg();
	}
	else if (strcmp(arg , "w")==0){
		info_wp();
	}
	else{
		printf("Unknown info parameter: %s\n",arg);
		printf("Usage: info [r|w]\n");
        printf("  r - Display values of all registers\n");
        printf("  w - Display watchpoint information\n");
	}
    return 0;
}

static int cmd_x(char *args){
    if (args == NULL) {
            printf("Argument lost, you may mean\n\tx [accessingNum] [adress]\n");
            return 0;
    }
    int num;
    swaddr_t star_adress;
    sscanf(args, "%d%x", &num, &star_adress);
    int i;
    for(i = 0; i < num; i++){

        printf("0x%08x ", swaddr_read(star_adress, 4));
        star_adress+=4;
    }
	printf("\n");
    return 0;
}



static int cmd_p(char *args){
	bool success;
	uint32_t ans = expr(args,&success);
	if(success)
		printf("%u\n",ans);
	else{
		printf("failed to evaluate expression\n");
	}
	return 0;
}

static int cmd_w(char* args){
    if (args == NULL) {
        printf("Argument lost, you may mean\n\tw [expression]\n");
        return 0;
	}
    WP *wp;
    bool suc;
    wp = new_wp();
    wp -> val = expr (args,&suc);
    if (!suc) { 
		Assert (1,"Wrong expression\n"); delete_wp(wp -> NO); return 0; 
	}
    printf ("Watchpoint %d: %s\n",wp -> NO, args);
    strcpy (wp -> args, args);
    printf ("Value : %d\n",wp -> val);
    return 0;
}

static int cmd_d(char* args){
	if (args == NULL) {
        printf("Argument lost, you may mean\n\td [watchpointNum]\n");
        return 0;
	}
    int num;
    sscanf(args, "%d", &num);
    delete_wp(num);
    
    return 0;
}

static int cmd_bt(char *args){
	PartOfStackFrame now;
	now.ret_addr = cpu.eip;
	int ebp = cpu.ebp;
	bool flag = true;
	int i = 0;
	//逐步将ebp后退
	while(ebp != 0){
		int j;
		for(j = 0; j < nr_symtab_entry; j++){
			if((symtab[j].st_info & 0xf) == STT_FUNC){
				//在这个函数里
				if(symtab[j].st_value <= now.ret_addr && now.ret_addr < symtab[j].st_value + symtab[j].st_size){
					if(flag){
						printf("#%d 0x%08x in function %s(): ", i++, now.ret_addr, strtab + symtab[j].st_name);
						flag = false;
					}
					else
						printf("#%d 0x%08x in function %s(): ", i++, now.ret_addr + 1, strtab + symtab[j].st_name);
					break;
				}
			}
		}

		now.prev_ebp = swaddr_read(ebp, 4);
		now.ret_addr = swaddr_read(ebp + 4, 4);
		int k = 0;
		for(k = 0; k < 4; k++){
			now.args[k] = swaddr_read(ebp + 8 + k * 4, 4);
		}
		printf("(0x%08x, 0x%08x, 0x%08x, 0x%08x)",now.args[0], now.args[1], now.args[2], now.args[3]);
		printf("\n");
		ebp = now.prev_ebp;
	}


	return 0;
}