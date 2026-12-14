/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <toolbox/assert.hh>
#include <toolbox/list.hh>

void tb::LIST::insert_front(tb::LIST_NODE_HEADER &node) {
    if (this->front) {
        ((tb::LIST_NODE_HEADER *)this->front)->prev = &node;
    }
    node.prev = NULL;
    node.next = this->front;
    this->front = &node;
    if (!this->back) {
        this->back = &node;
    }
}
void tb::LIST::insert_back(tb::LIST_NODE_HEADER &node) {
    if (this->back) {
        ((tb::LIST_NODE_HEADER *)this->back)->next = &node;
    }
    node.next = NULL;
    node.prev = this->back;
    this->back = &node;
    if (!this->front) {
        this->front = &node;
    }
}
void tb::LIST::insert_after(tb::LIST_NODE_HEADER &after, tb::LIST_NODE_HEADER &node) {
    tb_assert(&after != &node);
    node.prev = &after;
    node.next = after.next;
    if (node.next) {
        ((tb::LIST_NODE_HEADER *)node.next)->prev = &node;
    }
    after.next = &node;
    if (this->back == &after) {
        this->back = &node;
    }
}
void tb::LIST::insert_before(tb::LIST_NODE_HEADER &before, tb::LIST_NODE_HEADER &node) {
    tb_assert(&before != &node);
    node.next = &before;
    node.prev = before.prev;
    if (node.prev) {
        ((tb::LIST_NODE_HEADER *)node.prev)->next = &node;
    }
    before.prev = &node;
    if (this->front == &before) {
        this->front = &node;
    }
}
void tb::LIST::remove(tb::LIST_NODE_HEADER &node) {
    if (node.prev) {
        ((tb::LIST_NODE_HEADER *)node.prev)->next = node.next;
    }
    if (node.next) {
        ((tb::LIST_NODE_HEADER *)node.next)->prev = node.prev;
    }
    if (this->front == &node) {
        this->front = node.next;
    }
    if (this->back == &node) {
        this->back = node.prev;
    }
    tb_assert((this->front == NULL) == !this->back);
    node.prev = NULL;
    node.next = NULL;
}
