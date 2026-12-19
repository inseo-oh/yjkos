// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <stdint.h>

typedef uint32_t RESULT;

#define RESULT_OK 0
#define RESULT_ERR_TIMEOUT 0xc0000001
#define RESULT_ERR_IO 0xc0000002
#define RESULT_ERR_NON_PRESENT_PAGE 0xc0000003
#define RESULT_ERR_ACCESS_VIOLATION 0xc0000004
#define RESULT_ERR_NOT_ENOUGH_MEM 0xc0000005
#define RESULT_ERR_INVALID_EXECUTABLE 0xc0000006
#define RESULT_ERR_ILLEGAL_PTR 0xc0000007
#define RESULT_EOF 0xc0000008
#define RESULT_ERR_INVALID_ARG 0xc0000009
#define RESULT_ERR_INVALID_SYSCALL 0xc000000a
#define RESULT_ERR_SH_INVALID_NAME_OR_ARGS 0xcc000001
#define RESULT_ERR_SH_AMBIGUOUS_CMD 0xcc000002

static inline char const *strerror(RESULT result) {
    switch (result) {
    case RESULT_OK:
        return "Operation completed successfully";
    case RESULT_ERR_TIMEOUT:
        return "Operation timed out";
    case RESULT_ERR_IO:
        return "An input or output operation failed";
    case RESULT_ERR_NON_PRESENT_PAGE:
        return "The requested memory page is not present";
    case RESULT_ERR_ACCESS_VIOLATION:
        return "The requested access was denied";
    case RESULT_ERR_NOT_ENOUGH_MEM:
        return "Insufficient memory is available";
    case RESULT_ERR_INVALID_EXECUTABLE:
        return "The executable image is invalid";
    case RESULT_ERR_ILLEGAL_PTR:
        return "The pointer value is invalid";
    case RESULT_EOF:
        return "End of input or data was reached";
    case RESULT_ERR_INVALID_ARG:
        return "An argument is invalid";
    case RESULT_ERR_INVALID_SYSCALL:
        return "The system call number is not supported";
    case RESULT_ERR_SH_INVALID_NAME_OR_ARGS:
        return "The command name or its operands are not recognized";
    case RESULT_ERR_SH_AMBIGUOUS_CMD:
        return "The command name or an operand is ambiguous";
    }
    return "Unrecognized error code";
}
