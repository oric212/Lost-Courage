#ifndef SYS_LIST_H
#define SYS_LIST_H

#include "types.h"

/* A list whose entries know the one before them and the one behind them. */
typedef struct ListNode {
    struct ListNode *prev;
    struct ListNode *next;
} ListNode; /* 8, the entry's own data follow */

typedef struct {
    ListNode *first;
    ListNode *last;
    s32 num;
} List; /* 0xC */

void List_Init(List *list);
ListNode *List_GetFirst(List *list);
ListNode *List_GetLast(List *list);
s32 List_GetNum(List *list);
void List_AddFirst(List *list, ListNode *node);
void List_AddLast(List *list, ListNode *node);
s32 List_AddBefore(List *list, ListNode *at, ListNode *node);
s32 List_AddAfter(List *list, ListNode *at, ListNode *node);
ListNode *List_Remove(List *list, ListNode *node); /* returns `node` */
ListNode *List_RemoveFirst(List *list);
ListNode *List_RemoveLast(List *list);
ListNode *List_GetPrev(ListNode *node);
ListNode *List_GetNext(ListNode *node);

#endif
