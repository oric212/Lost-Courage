#include "common.h"
#include "sys/list.h"

void List_Init(List *list) {
    list->first = NULL;
    list->last = NULL;
    list->num = 0;
}

ListNode *List_GetFirst(List *list) {
    if (list == NULL) {
        return NULL;
    }
    return list->first;
}

ListNode *List_GetLast(List *list) {
    if (list == NULL) {
        return NULL;
    }
    return list->last;
}

s32 List_GetNum(List *list) {
    if (list == NULL) {
        return 0;
    }
    return list->num;
}

void List_AddFirst(List *list, ListNode *node) {
    if (list->first != NULL) {
        list->first->prev = node;
        node->prev = NULL;
        node->next = list->first;
        list->first = node;
    } else {
        list->first = node;
        list->last = node;
        node->next = node->prev = NULL;
    }
    list->num++;
}

void List_AddLast(List *list, ListNode *node) {
    if (list->first != NULL) {
        list->last->next = node;
        node->prev = list->last;
        node->next = NULL;
        list->last = node;
    } else {
        list->first = node;
        list->last = node;
        node->next = node->prev = NULL;
    }
    list->num++;
}

/* The next two return nothing, but are not `void`. */
s32 List_AddBefore(List *list, ListNode *at, ListNode *node) {
    if (at != NULL) {
        if (list->first == at) {
            List_AddFirst(list, node);
        } else {
            node->prev = at->prev;
            node->next = at;
            if (at->prev != NULL) {
                at->prev->next = node;
            }
            at->prev = node;
            list->num++;
        }
    }
}

s32 List_AddAfter(List *list, ListNode *at, ListNode *node) {
    if (at != NULL) {
        if (list->last == at) {
            List_AddLast(list, node);
        } else {
            node->prev = at;
            node->next = at->next;
            if (at->next != NULL) {
                at->next->prev = node;
            }
            at->next = node;
            list->num++;
        }
    }
}

ListNode *List_Remove(List *list, ListNode *node) {
    ListNode *prev;
    ListNode *next;

    if (node != NULL) {
        prev = node->prev;
        next = node->next;
        if (prev == NULL) {
            list->first = next;
        } else {
            prev->next = next;
        }
        if (next == NULL) {
            list->last = prev;
        } else {
            next->prev = prev;
        }
        node->next = NULL;
        node->prev = NULL;
        list->num--;
    }
    return node;
}

ListNode *List_RemoveFirst(List *list) {
    return List_Remove(list, list->first);
}

ListNode *List_RemoveLast(List *list) {
    return List_Remove(list, list->last);
}

ListNode *List_GetPrev(ListNode *node) {
    if (node == NULL) {
        return NULL;
    }
    return node->prev;
}

ListNode *List_GetNext(ListNode *node) {
    if (node == NULL) {
        return NULL;
    }
    return node->next;
}
