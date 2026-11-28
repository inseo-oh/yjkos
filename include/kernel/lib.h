/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_LIB_H__
#define YJKERNEL_KERNEL_LIB_H__
#include <stdbool.h>
#include <stddef.h>

/* arraylist ******************************************************************/

void remove_from_arraylist__(void *ptr, void *list, long *list_len, long item_size);
void *insert_into_arraylist__(void *ptr, long insert_idx, void *list, long *list_len, long item_size);

#define remove_from_arraylist(_ptr, _list, _list_len) remove_from_arraylist__((_ptr), (_list), (_list_len), sizeof(*(_ptr)))
#define insert_into_arraylist(_ptr, _insert_idx, _list, _list_len) insert_into_arraylist__((_ptr), (_insert_idx), (_list), (_list_len), sizeof(*(_ptr)))

/* string *********************************************************************/

char *kstrdup(char const *s);

#endif