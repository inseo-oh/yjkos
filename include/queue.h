// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <stdbool.h>
#include <vector.h>

#define QUEUE(T) struct { VECTOR(T) elements; }
#define queue_is_empty(queue) ((queue)->elements.len == 0)
#define queue_enqueue(queue, item) vector_insert(&(queue)->elements, &(item), 0)
#define queue_dequeue(queue, item_out) \
    (queue_is_empty(queue) ? false : (*(item_out) = (queue)->elements.data[0], vector_pop(&(queue)->elements), true))
#define queue_peek(queue, item_out) \
    (queue_is_empty(queue) ? false : (*(item_out) = (queue)->elements.data[0], true))
