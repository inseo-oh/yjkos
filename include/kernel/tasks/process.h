// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/mem/vmm.h>

typedef struct PROCESS {
    VMM_ADDRSPACE *addrspace;
    long priority;
    long ref_count;
} PROCESS;
RESULT process_create(PROCESS **process_out, bool is_user);
void process_destroy(PROCESS *self);
PROCESS *process_acquire_ref(PROCESS *self);
void process_release_ref(PROCESS *self);
long process_get_ref_count(PROCESS const *self);
