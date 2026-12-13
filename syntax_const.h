#ifndef _SYNTAX_CONST_H
#define _SYNTAX_CONST_H

typedef enum {
    SYNTAX_ADD,
    SYNTAX_SUB,
    SYNTAX_MUL,
    SYNTAX_DIV,
    SYNTAX_POWER,
    SYNTAX_LB,
    SYNTAX_RB,
    SYNTAX_ASIGN,
    SYNTAX_END,

    SYNTAX_IF,
    SYNTAX_WHILE,
    SYNTAX_VAR
} syntax_t;

typedef struct {
    const char *s;
    syntax_t op;
} syntax_pair;

static const syntax_pair grammar_syntax[] = {
    {"+", SYNTAX_ADD}, 
    {"-", SYNTAX_SUB},
    {"*", SYNTAX_MUL},
    {"/", SYNTAX_DIV},
    {"^", SYNTAX_POWER},
    {"(", SYNTAX_LB},
    {")", SYNTAX_RB},
    {"=", SYNTAX_ASIGN},
    {";", SYNTAX_END}
};

static const syntax_pair grammar_words[] = {
    {"if",    SYNTAX_IF},
    {"while", SYNTAX_WHILE},
    {"var",   SYNTAX_VAR}
};

#endif
