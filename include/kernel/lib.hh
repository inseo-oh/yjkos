/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_LIB_H__
#define YJKERNEL_KERNEL_LIB_H__
#include <stdbool.h>
#include <stddef.h>

/* arraylist ******************************************************************/

/**
 * Removes an item from an array list, shifts later items down, and decrements its length.
 * @param ptr Pointer to the item to remove.
 * @param list Base address of the array list.
 * @param list_len Pointer to the number of items in the list. The value is decremented.
 * @param item_size Size of each item in bytes.
 *
 * @note `ptr` must point to an item in `list`.
 */
void remove_from_arraylist__(void *ptr, void *list, long *list_len, long item_size);
/**
 * Inserts an item into an array list, shifts later items up, and increments its length on success.
 * @param ptr Pointer to the item to insert.
 * @param insert_idx Index at which to insert the item, from 0 through `*list_len`.
 * @param list Base address of the array list, or NULL if the list is empty.
 * @param list_len Pointer to the number of items in the list. The value is incremented on success.
 * @param item_size Size of each item in bytes.
 * @return Base address of the updated list, or NULL if allocation fails.
 *
 * @note The returned address may differ from `list`. Use it as the new list base.
 */
void *insert_into_arraylist__(void *ptr, long insert_idx, void *list, long *list_len, long item_size);

/**
 * Removes the item pointed to by `_ptr` from `_list` and decrements `*_list_len`.
 * @param _ptr Pointer to the item to remove.
 * @param _list Base address of the array list.
 * @param _list_len Pointer to the number of items in the list.
 *
 * @note The pointer `_ptr` must point to an item in `_list`.
 */
#define remove_from_arraylist(_ptr, _list, _list_len) remove_from_arraylist__((_ptr), (_list), (_list_len), sizeof(*(_ptr)))
/**
 * Inserts the item pointed to by `_ptr` into `_list` at `_insert_idx` and increments `*_list_len` on success.
 * @param _ptr Pointer to the item to insert.
 * @param _insert_idx Index at which to insert the item, from 0 through the list length.
 * @param _list Base address of the array list, or NULL if the list is empty.
 * @param _list_len Pointer to the number of items in the list.
 * @return Base address of the updated list, or NULL if allocation fails.
 *
 * @note The returned address may differ from `_list`. Use it as the new list base.
 */
#define insert_into_arraylist(_ptr, _insert_idx, _list, _list_len) insert_into_arraylist__((_ptr), (_insert_idx), (_list), (_list_len), sizeof(*(_ptr)))

/* string *********************************************************************/

/**
 * Allocates and returns a copy of a null-terminated string.
 * @param s String to copy. It must be null-terminated.
 * @return Pointer to the copy, or NULL if allocation fails.
 */
char *kstrdup(char const *s);

#endif
