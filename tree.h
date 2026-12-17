#ifndef _TREE_H
#define _TREE_H

#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#include "syntax_const.h"

typedef union {
    syntax_t synt;
    double value;
    size_t var;
} treeElement_t;

typedef enum {
    NODE_TYPE_SYNTAX = 1,
    NODE_TYPE_CONST,
    NODE_TYPE_VAR
} nodeType_t;

struct _node_t {
    struct _node_t *left;
    struct _node_t *right;

    nodeType_t type;
    treeElement_t data;
};

typedef struct _node_t node_t;

void fprintTreeElement(FILE *file, const node_t *node);
#define printTreeElement(node) fprintTreeElement(stdout, node)

void treeDump(node_t *node);

void treeDestroy(node_t *node);

node_t* NewNode(nodeType_t type, treeElement_t data, node_t *left, node_t *right);
node_t NewNodeStatic(nodeType_t type, treeElement_t data, node_t *left, node_t *right);


#define NEW_STATIC_CONST(v)               NewNodeStatic(NODE_TYPE_CONST,  (treeElement_t){.value = (v)},  NULL,    NULL)
#define NEW_STATIC_VAR(v)                 NewNodeStatic(NODE_TYPE_VAR,    (treeElement_t){.var   = (v)},  NULL,    NULL)
#define NEW_STATIC_SYNTAX(v, left, right) NewNodeStatic(NODE_TYPE_SYNTAX, (treeElement_t){.synt  = (v)}, (left),  (right))

#define NEW_CONST(v)               NewNode(NODE_TYPE_CONST,  (treeElement_t){.value = (v)},  NULL,    NULL)
#define NEW_VAR(v)                 NewNode(NODE_TYPE_VAR,    (treeElement_t){.var   = (v)},  NULL,    NULL)
#define NEW_SYNTAX(v, left, right) NewNode(NODE_TYPE_SYNTAX, (treeElement_t){.synt  = (v)}, (left),  (right))

#define   _ADD(left, right) NEW_SYNTAX(SYNTAX_ADD,   (left), (right))
#define   _SUB(left, right) NEW_SYNTAX(SYNTAX_SUB,   (left), (right))
#define   _MUL(left, right) NEW_SYNTAX(SYNTAX_MUL,   (left), (right))
#define   _DIV(left, right) NEW_SYNTAX(SYNTAX_DIV,   (left), (right))
#define _POWER(left, right) NEW_SYNTAX(SYNTAX_POWER, (left), (right))
#define    _LB()            NEW_SYNTAX(SYNTAX_LB,     NULL,   NULL)
#define    _RB()            NEW_SYNTAX(SYNTAX_RB,     NULL,   NULL)
#define   _END()            NEW_SYNTAX(SYNTAX_RB,     NULL,   NULL)

#define  IS_CONST(node) ((node)->type == NODE_TYPE_CONST)
#define    IS_VAR(node) ((node)->type == NODE_TYPE_VAR)
#define IS_SYNTAX(node) ((node)->type == NODE_TYPE_SYNTAX)

#define READ_CMP_AND_NEW_NODE(func, _FUNC) if (!strcmp(name, func)) return _FUNC(readNodeBrackets(buffer, pos));

#endif
