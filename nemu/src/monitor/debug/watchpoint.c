#include "monitor/watchpoint.h"
#include "monitor/expr.h"

#define NR_WP 32

static WP wp_pool[NR_WP];
static WP *head, *free_;

void init_wp_pool() {
	int i;
	for(i = 0; i < NR_WP; i ++) {
		wp_pool[i].NO = i;
		wp_pool[i].next = &wp_pool[i + 1];
	}
	wp_pool[NR_WP - 1].next = NULL;/*最后一个节点的指针为空指针*/

	head = NULL;
	free_ = wp_pool;/*创建空链表*/
}

/* TODO: Implement the functionality of watchpoint */

WP* new_wp(){
    WP *n, *p;
    n = free_;
    p = head;
    free_ = free_ -> next;
    n -> next = NULL;
    if(p == NULL) { head = n; p = head;}
    else{
        while (p -> next) p = p ->next;
        p -> next = n;
    }
    return n;
}

