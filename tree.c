#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

#include "tree.h"
#include "log.h"
#include "common.h"


static void writeNodeGraph(FILE *file, const node_t *node);
static size_t var2index(char name);

static int  GLOBAL_FILE_LOG_PNG_NUM = 0;
static long GLOBAL_VAR_MASSIVE[52] = {};

// void treeDump(node_t *root) {
//     assert(root);
//
//     logInfo("--TREE-DUMP--");
//
//     FILE *file = fopen("graph.txt", "w");
//     if (file == NULL) return;
//
//     fprintf(file, "digraph {\n");
//     fprintf(file, "splines=line\n");
//     fprintf(file, "V%p[shape=Mrecord]\n", root);
//     writeNodeGraph(file, root);
//     fprintf(file, "}");
//
//     fclose(file);
//
//     char filename[20] = {};
//     sprintf(filename, "gr%d.png", GLOBAL_FILE_LOG_PNG_NUM);
//
//     char command[60] = {};
//     sprintf(command, "dot graph.txt -Tpng -o %s", filename);
//     system(command);
//     logInfo("<img height=400 src=\"%s\">", filename);
//
//     GLOBAL_FILE_LOG_PNG_NUM++;
//
//     logInfo("--END-TREE-DUMP--");
// }

// static void writeNodeGraph(FILE *file, const node_t *node) {
//     assert(file);
//     assert(node);
//
//     if (node == NULL) return;
//
//     fprintf(file, "V%p[label=\"", node);
//     fprintf(file, "TODO\"");
//
//     switch (node->type) {
//         case NODE_TYPE_OPERATOR:
//             fprintf(file, "shape=\"circle\", style=\"filled\", color=\"#808000\", fillcolor=\"#FFFFC0\"]\n");
//             break;
//         case NODE_TYPE_CONST:
//             fprintf(file, "shape=\"octagon\", style=\"filled\", color=\"#008080\", fillcolor=\"#C0FFFF\"]\n");
//             break;
//         case NODE_TYPE_VAR:
//             fprintf(file, "shape=\"Mrecord\", style=\"filled\", color=\"#800080\", fillcolor=\"#FFC0FF\"]\n");
//             break;
//     }
//
//     if (node->left) {
//         fprintf(file, "V%p -> V%p\n", node, node->left);
//         writeNodeGraph(file, node->left);
//     } else if (node->right) {
//         fprintf(file, "V%p -> NULL%p[color=\"white\"]\n", node, node);
//         fprintf(file, "NULL%p[color=\"white\", label=\"\"]\n", node);
//     }
//     if (node->right) {
//         fprintf(file, "V%p -> V%p\n", node, node->right);
//         writeNodeGraph(file, node->right);
//     } else if (node->left) {
//         fprintf(file, "V%p -> NULL%p[color=\"white\"]\n", node, node);
//         fprintf(file, "NULL%p[color=\"white\", label=\"\"]\n", node);
//     }
// }

void treeDestroy(node_t *node) {
    assert(node);

    if (node->left) {
        treeDestroy(node->left);
    }
    if (node->right) {
        treeDestroy(node->right);
    }
    free(node);
}

static size_t var2index(char name) {
    if (name <= 'Z') return name - 'A';
    return name - 'a';
}

void setVar(char var, double value) {
    GLOBAL_VAR_MASSIVE[var2index(var)] = value;
}

double getVar(char var) {
    return GLOBAL_VAR_MASSIVE[var2index(var)];
}

node_t* NewNode(nodeType_t type, treeElement_t data, node_t *left, node_t *right) {
    node_t *node = (node_t*)calloc(1, sizeof(node_t));
    
    if (node) {
        node->type = type;
        node->data = data;
        node->left = left;
        node->right = right;
    }

    return node;
}

node_t NewNodeStatic(nodeType_t type, treeElement_t data, node_t *left, node_t *right) {
    node_t node = {};
    
    node.type = type;
    node.data = data;
    node.left = left;
    node.right = right;

    return node;
}
