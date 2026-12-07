/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/list.hh>

void tb::list::insert_front(tb::LIST *self, tb::LIST_NODE_HEADER *node) {
    if (self->front) {
        ((tb::LIST_NODE_HEADER *)self->front)->prev = node;
    }
    node->prev = NULL;
    node->next = self->front;
    self->front = node;
    if (!self->back) {
        self->back = node;
    }
}
void tb::list::insert_back(tb::LIST *self, tb::LIST_NODE_HEADER *node) {
    if (self->back) {
        ((tb::LIST_NODE_HEADER *)self->back)->next = node;
    }
    node->next = NULL;
    node->prev = self->back;
    self->back = node;
    if (!self->front) {
        self->front = node;
    }
}
void tb::list::insert_after(tb::LIST *self, tb::LIST_NODE_HEADER *after, tb::LIST_NODE_HEADER *node) {
    tb_assert(after != node);
    node->prev = after;
    node->next = after->next;
    if (node->next) {
        ((tb::LIST_NODE_HEADER *)node->next)->prev = node;
    }
    after->next = node;
    if (self->back == after) {
        self->back = node;
    }
}
void tb::list::insert_before(tb::LIST *self, tb::LIST_NODE_HEADER *before, tb::LIST_NODE_HEADER *node) {
    tb_assert(before != node);
    node->next = before;
    node->prev = before->prev;
    if (node->prev) {
        ((tb::LIST_NODE_HEADER *)node->prev)->next = node;
    }
    before->prev = node;
    if (self->front == before) {
        self->front = node;
    }
}
void tb::list::remove(tb::LIST *self, tb::LIST_NODE_HEADER *node) {
    if (node->prev) {
        ((tb::LIST_NODE_HEADER *)node->prev)->next = node->next;
    }
    if (node->next) {
        ((tb::LIST_NODE_HEADER *)node->next)->prev = node->prev;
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
