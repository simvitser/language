#ifndef _PARSER_H
#define _PARSER_H

#include "tree.h"

typedef struct {
    const char *s;
    int len;
    size_t index;
} name_pair;

ssize_t parseString(const char *s);

#endif
