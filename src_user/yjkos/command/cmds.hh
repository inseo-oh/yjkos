/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef COMMANDS_CMDS_HH__
#define COMMANDS_CMDS_HH__
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

struct SUGGESTION {
    char *value;
    char const *help;
};

struct ARG_LIST {
    tb::VECTOR<char *> values;

    ARG_LIST();
    ~ARG_LIST();

    krnl::RESULT append_owned(char *value);

    char *operator[](long idx) const;

    long len() const;

private:
    ARG_LIST(ARG_LIST const &);
    ARG_LIST &operator=(ARG_LIST const &);
};

struct COMPLETION_PROVIDER {
    void (*choices)(tb::VECTOR<SUGGESTION> *suggestions_out, void *completion_ctx);
};

struct CMD {
    char const *name;
    char const *help;

    // clang-format off
    krnl::RESULT (*param)(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const &args, long arg_idx);
    // clang-format on

    void (*execute)(ARG_LIST const &args);
};

struct KEYWORD {
    char const *name;
    char const *help;
};

krnl::RESULT make_keyword_param(COMPLETION_PROVIDER **completion_provider_out, KEYWORD const *keywords, long keywords_len);
template <size_t N>
static inline krnl::RESULT keyword_param(COMPLETION_PROVIDER **completion_provider_out, KEYWORD const (&keywords)[N]) {
    return make_keyword_param(completion_provider_out, keywords, N);
}

extern CMD cmd_reboot;
extern CMD cmd_dir;
extern CMD cmd_cd;

#endif
