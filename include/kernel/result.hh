/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_RESULT_HH__
#define INCLUDE_KERNEL_RESULT_HH__

namespace krnl {

/** Result of an operation. */
enum RESULT {
    RESULT_OK = 0,
    RESULT_ERR_TIMEOUT = 0xc000001,
    RESULT_ERR_IO = 0xc000002,
    RESULT_ERR_NON_PRESENT_PAGE = 0xc000003,
    RESULT_ERR_ACCESS_VIOLATION = 0xc000004,
    RESULT_ERR_NOT_ENOUGH_MEMORY = 0xc000005,
    RESULT_ERR_INVALID_EXECUTABLE = 0xc000006,
    RESULT_ERR_ILLEGAL_POINTER = 0xc000007,
    RESULT_EOF = 0xc0000008,
    RESULT_ERR_INVALID_ARGUMENT = 0xc000009,
    RESULT_ERR_INVALID_SYSTEM_CALL = 0xc00000a,
    RESULT_ERR_SH_INVALID_NAME_OR_ARGS = 0xcc00001,
    RESULT_ERR_SH_AMBIGUOUS_COMMAND = 0xcc00002
};

inline char const *strerror(RESULT result) {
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
    case RESULT_ERR_NOT_ENOUGH_MEMORY:
        return "Insufficient memory is available";
    case RESULT_ERR_INVALID_EXECUTABLE:
        return "The executable image is invalid";
    case RESULT_ERR_ILLEGAL_POINTER:
        return "The pointer value is invalid";
    case RESULT_EOF:
        return "End of input or data was reached";
    case RESULT_ERR_INVALID_ARGUMENT:
        return "An argument is invalid";
    case RESULT_ERR_INVALID_SYSTEM_CALL:
        return "The system call number is not supported";
    case RESULT_ERR_SH_INVALID_NAME_OR_ARGS:
        return "The command name or its operands are not recognized";
    case RESULT_ERR_SH_AMBIGUOUS_COMMAND:
        return "The command name or an operand is ambiguous";
    }
    return "Unrecognized error code";
}

} // namespace krnl

#endif
