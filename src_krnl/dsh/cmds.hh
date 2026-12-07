/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_DIAGSHELL_CMDS_HH__
#define YJKERNEL_KERNEL_DIAGSHELL_CMDS_HH__
#include <stddef.h>
#include <kernel/diagsh.hh>
#include <kernel/result.hh>
#include <vector.hh>

/** A value and help text shown as a command-completion suggestion. */
typedef struct {
    char *value;      /**< Suggested command name or parameter value. The caller frees this string. */
    char const *help; /**< Description shown with the suggestion. The caller does not free this string. */
} SUGGESTION;

/** Owns the strings passed as arguments to a diagnostic command. */
struct ARG_LIST {
    tb::VECTOR<char *> values; /**< Owned argument strings, in command-line order. */

    ARG_LIST();
    ~ARG_LIST();

    /**
     * Adds a string and takes ownership of it, even if appending fails.
     * @param value Heap-allocated string to take ownership of.
     * @return krnl::RESULT_OK on success; otherwise, an error code. On failure,
     *         `value` is freed by this object.
     */
    krnl::RESULT append_owned(char *value);

    /**
     * Returns the argument at `index`.
     * @param index Argument index in `[0, len())`.
     * @return The argument string at that index.
     */
    char *operator[](long index) const;

    /** @return Number of arguments in the list. */
    long len() const;

private:
    ARG_LIST(ARG_LIST const &);
    ARG_LIST &operator=(ARG_LIST const &);
};

/**
 * Interface for values that provide context-sensitive completion suggestions.
 * Embed this structure as the first member of the completion context.
 */
typedef struct {
    /**
     * Returns suggestions for the current context.
     * @param sugg_out Output parameter that receives the suggestion array.
     * @param self_ Context object associated with this completable value.
     *
     * @note The callback allocates the suggestion array and each `value` string. The caller frees them.
     */
    void (*choices)(tb::VECTOR<SUGGESTION> *sugg_out, void *self_);
} COMPLETABLE_HEADER;

/** Describes a diagnostic shell command and its arguments. */
typedef struct {
    char const *name; /**< Command name. */
    char const *help; /**< Short description shown in command help. */

    /**
     * Describes the argument at `arg_index` and provides its completion options.
     * @param param_out Output parameter that receives the completion interface, or NULL if no argument is expected.
     * @param args Arguments already entered, excluding the command name.
     * @param arg_index Zero-based index of the argument to describe.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     *         When no argument is expected at `arg_index`, sets `*param_out` to NULL.
     */
    // clang-format off
    krnl::RESULT (*parameter)(COMPLETABLE_HEADER **param_out, ARG_LIST const &args, long arg_index);
    // clang-format on

    /**
     * Executes the command.
     * @param args Command arguments, excluding the command name.
     */
    void (*execute)(ARG_LIST const &args);
} COMMAND;

/** A keyword value available for command completion. */
typedef struct {
    char const *name; /**< Keyword value. */
    char const *help; /**< Description shown with the keyword. */
} KEYWORD;

/** @cond INTERNAL */
krnl::RESULT diagshell_keyword_parameter__(COMPLETABLE_HEADER **compl_out, KEYWORD const *keywords, long keywords_len);
/** @endcond */
/**
 * Defines a completion parameter from the keyword array `_keywords`.
 * @param _compl_out Output parameter that receives the completion interface.
 * @param _keywords Array of keyword values and descriptions.
 */
template <size_t N>
static inline krnl::RESULT keyword_parameter(COMPLETABLE_HEADER **compl_out, KEYWORD const (&keywords)[N]) {
    return diagshell_keyword_parameter__(compl_out, keywords, N);
}

/** Diagnostic shell command that reboots the system. */
extern COMMAND diagshell_reboot;
/** Diagnostic shell command that displays kernel information. */
extern COMMAND diagshell_show;

#endif
