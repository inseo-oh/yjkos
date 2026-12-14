/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_CTORS_HH__
#define YJKOS_TOOLBOX_CTORS_HH__
#include <stdint.h>

namespace tb {

typedef void (*CONSTRUCTOR)(void);

extern "C" {
extern CONSTRUCTOR __ctors_begin__[];
extern CONSTRUCTOR __ctors_end__[];
extern CONSTRUCTOR __init_array_begin__[];
extern CONSTRUCTOR __init_array_end__[];
}

/** Runs legacy constructors in reverse order and init-array entries in link order. */
static inline void run_constructors(void) {
    CONSTRUCTOR *ctor;

    for (ctor = __ctors_end__; ctor > __ctors_begin__;) {
        --ctor;
        if (*ctor != 0 && (uintptr_t)*ctor != (uintptr_t)-1) {
            (*ctor)();
        }
    }

    for (ctor = __init_array_begin__; ctor < __init_array_end__; ++ctor) {
        if (*ctor != 0) {
            (*ctor)();
        }
    }
}

} // namespace tb
#endif
