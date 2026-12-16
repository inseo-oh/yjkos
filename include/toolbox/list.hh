/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_LIST_HH__
#define YJKOS_TOOLBOX_LIST_HH__

namespace tb {

struct LIST_NODE_HEADER {
    void *prev;
    void *next;
};

struct LIST {
    void *front;
    void *back;

    void insert_front(LIST_NODE_HEADER &node);
    void insert_back(LIST_NODE_HEADER &node);
    void insert_after(LIST_NODE_HEADER &after, LIST_NODE_HEADER &node);
    void insert_before(LIST_NODE_HEADER &before, LIST_NODE_HEADER &node);
    void remove(LIST_NODE_HEADER &node);
};

} // namespace tb

#endif
