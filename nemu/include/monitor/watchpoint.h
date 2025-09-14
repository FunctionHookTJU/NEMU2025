#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include "common.h"

typedef struct watchpoint {
	int NO;/*编号*/
	struct watchpoint *next;/*下一个节点*/

	/* TODO: Add more members if necessary */
	char args[32];
	int val;

} WP;
WP * new_wp();
void delete_wp();
void free_wp();
void info_wp();
bool check_wp();


#endif
