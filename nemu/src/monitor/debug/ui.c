#include "monitor/monitor.h"
#include "monitor/expr.h"
#include "monitor/watchpoint.h"
#include "nemu.h"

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

static int cmd_c(char *args) {
	cpu_exec(-1);
	return 0;
}

static int cmd_q(char *args) {
	return -1;
}
static int cmd_si(char *args) {
    cpu_exec(1); // 只执行一条指令
    return 0;
}

static int cmd_help(char *args);

static int cmd_info_r(char *args);

static struct {
	char *name;
	char *description;
	int (*handler) (char *);/*接受参数是字符串，返回值是整形的函数*/
} cmd_table [] = {/*系统中的命令就在这里，*/
	{ "help", "Display informations about all supported commands", cmd_help },
	{ "c", "Continue the execution of the program", cmd_c },
	{ "q", "Exit NEMU", cmd_q },
	{ "si", "Execute one instruction and stop", cmd_si },
	{ "info r","Display valudes of all registers",cmd_info_r},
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

static int cmd_info_r(char *args){
	int i;
	// 打印32位通用寄存器
    printf("32-bit general purpose registers:\n");
    for(i = 0; i < 8; i++) {
        printf("%s: 0x%08x\n", regsl[i], reg_l(i));
    }
    // 打印16位通用寄存器
    printf("\n16-bit general purpose registers:\n");
    for(i = 0; i < 8; i++) {
        printf("%s: 0x%04x\n", regsw[i], reg_w(i));
    }
    // 打印8位通用寄存器
    printf("\n8-bit general purpose registers:\n");
    for(i = 0; i < 8; i++) {
        printf("%s: 0x%02x\n", regsb[i], reg_b(i));
    }
    // 打印eip
    printf("\neip: 0x%08x\n", cpu.eip);
    // 打印eflags
    printf("eflags: 0x%08x\n", cpu.eflags.val);
    // 详细打印eflags中的各个标志位
    printf("  CF: %d  PF: %d  AF: %d  ZF: %d  SF: %d  TF: %d  IF: %d  DF: %d  OF: %d\n", 
           cpu.eflags.CF, cpu.eflags.PF, cpu.eflags.AF, cpu.eflags.ZF, 
           cpu.eflags.SF, cpu.eflags.TF, cpu.eflags.IF, cpu.eflags.DF, cpu.eflags.OF);
    return 0;

}