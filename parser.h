#ifndef _PARSER_H
#define _PARSER_H

#include "tree.h"

ssize_t parseString(const char *s, FILE *file);

typedef struct {
    const char *s;
    int len;
    size_t index;
} name_pair;

const char *getStringSyntax(syntax_t val);
name_pair getStringVar(size_t var);

#endif
