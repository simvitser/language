#ifndef _SYNTAX_CONST_H
#define _SYNTAX_CONST_H

typedef enum {
    SYNTAX_ADD,
    SYNTAX_SUB,
    SYNTAX_MUL,
    SYNTAX_DIV,
    SYNTAX_POWER,

    SYNTAX_MORE_EQUAL,
    SYNTAX_LESS_EQUAL,
    SYNTAX_MORE,
    SYNTAX_LESS,
    SYNTAX_NOT_EQUAL,
    SYNTAX_EQUAL,

    SYNTAX_LB,
    SYNTAX_RB,
    SYNTAX_FLB,
    SYNTAX_FRB,
    SYNTAX_ASIGN,
    SYNTAX_COMMA,
    SYNTAX_END,

    SYNTAX_IF,
    SYNTAX_WHILE,
    SYNTAX_OUT,
    SYNTAX_IN,
    SYNTAX_VAR,
    SYNTAX_DEF,
    SYNTAX_CALL,
    SYNTAX_RET
} syntax_t;

typedef struct {
    const char *s;
    syntax_t op;
} syntax_pair;

static const syntax_pair grammar_syntax[] = {
    {"**", SYNTAX_POWER},
    {"+",  SYNTAX_ADD}, 
    {"-",  SYNTAX_SUB},
    {"*",  SYNTAX_MUL},
    {"/",  SYNTAX_DIV},
    {"^",  SYNTAX_POWER},

    {">=", SYNTAX_MORE_EQUAL},
    {"<=", SYNTAX_LESS_EQUAL},
    {">",  SYNTAX_MORE},
    {"<",  SYNTAX_LESS},
    {"!=", SYNTAX_NOT_EQUAL},
    {"==", SYNTAX_EQUAL},

    {"(",  SYNTAX_LB},
    {")",  SYNTAX_RB},
    {"{",  SYNTAX_FLB},
    {"}",  SYNTAX_FRB},
    {"=",  SYNTAX_ASIGN},
    {";",  SYNTAX_END},
    {",",  SYNTAX_COMMA}
};

static const syntax_pair grammar_words[] = {
    {"if",     SYNTAX_IF},
    {"while",  SYNTAX_WHILE},
    {"out",    SYNTAX_OUT},
    {"in",     SYNTAX_IN},
    {"def",    SYNTAX_DEF},
    {"call",   SYNTAX_CALL},
    {"var",    SYNTAX_VAR},
    {"return", SYNTAX_RET}
};

#endif
