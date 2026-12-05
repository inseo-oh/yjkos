/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.hh>
#include <toolbox.hh>

void tb::list::insert_front(TB_LIST *self, TB_LIST_NODE_HEADER *node) {
    if (self->front) {
        ((TB_LIST_NODE_HEADER *)self->front)->prev = node;
    }
    node->prev = NULL;
    node->next = self->front;
    self->front = node;
    if (!self->back) {
        self->back = node;
    }
}
void tb::list::insert_back(TB_LIST *self, TB_LIST_NODE_HEADER *node) {
    if (self->back) {
        ((TB_LIST_NODE_HEADER *)self->back)->next = node;
    }
    node->next = NULL;
    node->prev = self->back;
    self->back = node;
    if (!self->front) {
        self->front = node;
    }
}
void tb::list::insert_after(TB_LIST *self, TB_LIST_NODE_HEADER *after, TB_LIST_NODE_HEADER *node) {
    tb_assert(after != node);
    node->prev = after;
    node->next = after->next;
    if (node->next) {
        ((TB_LIST_NODE_HEADER *)node->next)->prev = node;
    }
    after->next = node;
    if (self->back == after) {
        self->back = node;
    }
}
void tb::list::insert_before(TB_LIST *self, TB_LIST_NODE_HEADER *before, TB_LIST_NODE_HEADER *node) {
    tb_assert(before != node);
    node->next = before;
    node->prev = before->prev;
    if (node->prev) {
        ((TB_LIST_NODE_HEADER *)node->prev)->next = node;
    }
    before->prev = node;
    if (self->front == before) {
        self->front = node;
    }
}
void tb::list::remove(TB_LIST *self, TB_LIST_NODE_HEADER *node) {
    if (node->prev) {
        ((TB_LIST_NODE_HEADER *)node->prev)->next = node->next;
    }
    if (node->next) {
        ((TB_LIST_NODE_HEADER *)node->next)->prev = node->prev;
    }
    if (self->front == node) {
        self->front = node->next;
    }
    if (self->back == node) {
        self->back = node->prev;
    }
    tb_assert((self->front == NULL) == !self->back);
    node->prev = NULL;
    node->next = NULL;
}
