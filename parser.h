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

#define EMIT(command, ...) fprintf(file, command "\n", ##__VA_ARGS__)

#define EMIT_ADD()   EMIT("ADD")
#define EMIT_SUB()   EMIT("SUB")
#define EMIT_MUL()   EMIT("MUL")
#define EMIT_DIV()   EMIT("DIV")
#define EMIT_POWER() EMIT("POWER")
#define EMIT_RET()   EMIT("RET")
#define EMIT_CALL()  EMIT("CALL")
#define EMIT_IN()    EMIT("IN")
#define EMIT_OUT()   EMIT("OUT")

#define EMIT_PUSH(el) EMIT("PUSH " el)
#define EMIT_POP(el)  EMIT("POP "  el)

#define EMIT_JMP(tag) EMIT("JMP " tag)
#define EMIT_JA(tag)  EMIT("JA " tag)
#define EMIT_JAE(tag) EMIT("JAE " tag)
#define EMIT_JB(tag)  EMIT("JB " tag)
#define EMIT_JBE(tag) EMIT("JBE " tag)
#define EMIT_JE(tag)  EMIT("JE " tag)
#define EMIT_JNE(tag) EMIT("JNE " tag)

#define EMIT_TAG(tag) EMIT(":" tag)


#endif
