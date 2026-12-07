/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_LIST_HH__
#define YJKOS_TOOLBOX_LIST_HH__
#include <toolbox/base.hh>

namespace tb {

namespace list {

/**
 * Inserts `node` at the front of the list.
 * @param self List to update.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_front(LIST *self, LIST_NODE_HEADER *node);

/**
 * Inserts `node` at the back of the list.
 * @param self List to update.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_back(LIST *self, LIST_NODE_HEADER *node);

/**
 * Inserts `node` after `after`.
 * @param self List to update.
 * @param after Existing node after which to insert `node`.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_after(LIST *self, LIST_NODE_HEADER *after, LIST_NODE_HEADER *node);

/**
 * Inserts `node` before `before`.
 * @param self List to update.
 * @param before Existing node before which to insert `node`.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_before(LIST *self, LIST_NODE_HEADER *before, LIST_NODE_HEADER *node);

/**
 * Removes `node` from the list and clears its link fields.
 * @param self List to update.
 * @param node Node to remove. It must belong to `self`.
 */
void remove(LIST *self, LIST_NODE_HEADER *node);

} // namespace list

} // namespace tb

#endif
