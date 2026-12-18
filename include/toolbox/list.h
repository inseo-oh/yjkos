// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

typedef struct LIST_NODE_HEADER {
    void *prev;
    void *next;
} LIST_NODE_HEADER;

typedef struct LIST {
    void *front;
    void *back;
} LIST;

void list_insert_front(LIST *self, LIST_NODE_HEADER *node);
void list_insert_back(LIST *self, LIST_NODE_HEADER *node);
void list_insert_after(LIST *self, LIST_NODE_HEADER *after, LIST_NODE_HEADER *node);
void list_insert_before(LIST *self, LIST_NODE_HEADER *before, LIST_NODE_HEADER *node);
void list_remove(LIST *self, LIST_NODE_HEADER *node);
