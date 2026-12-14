/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_LIST_HH__
#define YJKOS_TOOLBOX_LIST_HH__

namespace tb {

/**
 * Link fields embedded in a node stored in a LIST.
 * This must be the first member of the containing node structure.
 */
struct LIST_NODE_HEADER {
    void *prev; /**< Previous node, or NULL if this is the first node. */
    void *next; /**< Next node, or NULL if this is the last node. */
};

/** Doubly linked list of nodes that begin with a LIST_NODE_HEADER. */
struct LIST {
    void *front; /**< First node, or NULL if the list is empty. */
    void *back;  /**< Last node, or NULL if the list is empty. */

    /**
     * Inserts `node` at the front of the list.
     * @param node Node to insert. It must not already belong to a list.
     */
    void insert_front(LIST_NODE_HEADER &node);
    /**
     * Inserts `node` at the back of the list.
     * @param node Node to insert. It must not already belong to a list.
     */
    void insert_back(LIST_NODE_HEADER &node);
    /**
     * Inserts `node` after `after`.
     * @param after Existing node after which to insert `node`.
     * @param node Node to insert. It must not already belong to a list.
     */
    void insert_after(LIST_NODE_HEADER &after, LIST_NODE_HEADER &node);
    /**
     * Inserts `node` before `before`.
     * @param before Existing node before which to insert `node`.
     * @param node Node to insert. It must not already belong to a list.
     */
    void insert_before(LIST_NODE_HEADER &before, LIST_NODE_HEADER &node);
    /**
     * Removes `node` from the list and clears its link fields.
     * @param node Node to remove. It must belong to this list.
     */
    void remove(LIST_NODE_HEADER &node);
};

} // namespace tb

#endif
