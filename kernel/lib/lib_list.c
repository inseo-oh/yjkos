/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.h>
#include <kernel/lib.h>

void list_insert_front(LIST *self, LIST_NODE_HEADER *node) {
    if (self->front) {
        ((LIST_NODE_HEADER *)self->front)->prev = node;
    }
    node->prev = NULL;
    node->next = self->front;
    self->front = node;
    if (!self->back) {
        self->back = node;
    }
}
void list_insert_back(LIST *self, LIST_NODE_HEADER *node) {
    if (self->back) {
        ((LIST_NODE_HEADER *)self->back)->next = node;
    }
    node->next = NULL;
    node->prev = self->back;
    self->back = node;
    if (!self->front) {
        self->front = node;
    }
}
void list_insert_after(LIST *self, LIST_NODE_HEADER *after, LIST_NODE_HEADER *node) {
    kassert(after != node);
    node->prev = after;
    node->next = after->next;
    if (node->next) {
        ((LIST_NODE_HEADER *)node->next)->prev = node;
    }
    after->next = node;
    if (self->back == after) {
        self->back = node;
    }
}
void list_insert_before(LIST *self, LIST_NODE_HEADER *before, LIST_NODE_HEADER *node) {
    kassert(before != node);
    node->next = before;
    node->prev = before->prev;
    if (node->prev) {
        ((LIST_NODE_HEADER *)node->prev)->next = node;
    }
    before->prev = node;
    if (self->front == before) {
        self->front = node;
    }
}
void list_remove(LIST *self, LIST_NODE_HEADER *node) {
    if (node->prev) {
        ((LIST_NODE_HEADER *)node->prev)->next = node->next;
    }
    if (node->next) {
        ((LIST_NODE_HEADER *)node->next)->prev = node->prev;
    }
    if (self->front == node) {
        self->front = node->next;
    }
    if (self->back == node) {
        self->back = node->prev;
    }
    kassert((self->front == NULL) == !self->back);
    node->prev = NULL;
    node->next = NULL;
}
