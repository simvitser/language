#ifndef _PARSER_H
#define _PARSER_H

#include "tree.h"

node_t* parseString(const char *s, FILE *file);

typedef struct {
    const char *s;
    int len;
    size_t index;
} name_pair;

const char *getStringSyntax(syntax_t val);
name_pair getStringVar(size_t var);

ssize_t CcodePrint(node_t* node, FILE *file);
ssize_t ALCOcodePrint(node_t* node, FILE *file);

void treeWrite(node_t* node, node_t *parent, FILE *file);
node_t* treeRead(const char *s, int *pos);

ssize_t writeNode2asm(node_t *node, FILE *file);

node_t *fixTree(node_t *node, node_t *parent);

void generateCode(node_t *node, FILE *file);

#define EMIT(command, ...) fprintf(file, command "\n", ##__VA_ARGS__)

#define EMIT_COMMENT(comment, ...) EMIT("; " comment, ##__VA_ARGS__)

#define EMIT_ADD()   EMIT("ADD")
#define EMIT_SUB()   EMIT("SUB")
#define EMIT_MUL()   EMIT("MUL")
#define EMIT_DIV()   EMIT("DIV")
#define EMIT_POWER() EMIT("POWER")
#define EMIT_RET()   EMIT("RET")
#define EMIT_IN()    EMIT("IN")
#define EMIT_OUT()   EMIT("OUT")

#define EMIT_PUSH(el, ...) EMIT("PUSH " el, ##__VA_ARGS__)
#define EMIT_POP(el, ...)  EMIT("POP "  el, ##__VA_ARGS__)

#define EMIT_JMP(tag, ...) EMIT("JMP " tag, ##__VA_ARGS__)
#define EMIT_JA(tag, ...)  EMIT("JA " tag, ##__VA_ARGS__)
#define EMIT_JAE(tag, ...) EMIT("JAE " tag, ##__VA_ARGS__)
#define EMIT_JB(tag, ...)  EMIT("JB " tag, ##__VA_ARGS__)
#define EMIT_JBE(tag, ...) EMIT("JBE " tag, ##__VA_ARGS__)
#define EMIT_JE(tag, ...)  EMIT("JE " tag, ##__VA_ARGS__)
#define EMIT_JNE(tag, ...) EMIT("JNE " tag, ##__VA_ARGS__)

#define EMIT_CALL(func, ...) EMIT("CALL " func, ##__VA_ARGS__)

#define EMIT_TAG(tag, ...) EMIT(":" tag, ##__VA_ARGS__)

#define EMIT_PUSH_BX_SHIFT(shift, ...) \
    EMIT_PUSH("BX"); \
    EMIT_PUSH(shift, ##__VA_ARGS__); \
    EMIT_ADD(); \
    EMIT_POP("CX"); \
    EMIT_PUSH("[CX]");

#define EMIT_POP_BX_SHIFT(shift, ...) \
    EMIT_PUSH("BX"); \
    EMIT_PUSH(shift, ##__VA_ARGS__); \
    EMIT_ADD(); \
    EMIT_POP("CX"); \
    EMIT_POP("[CX]");

#define EMIT_BX_ADD(n, ...) \
    EMIT_PUSH("BX"); \
    EMIT_PUSH(n, ##__VA_ARGS__); \
    EMIT_ADD(); \
    EMIT_POP("BX");

#endif
