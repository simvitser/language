#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <ctype.h>

#include "parser.h"
#include "syntax_const.h"
#include "common.h"
#include "log.h"


static node_t    GLOBAL_NODES_ARRAY[10000] = {};
static name_pair GLOBAL_NAMES_TABLE[10000] = {};
static size_t    GLOBAL_NAMES_NOW = 0;
static size_t    GLOBAL_ARRAY_POS = 0;


static ssize_t tokenizeString(const char *s);

static void       clearSpaces(const char *s, ssize_t *pos);
static ssize_t   tokenizeWord(const char *s, ssize_t *pos);
static ssize_t tokenizeSyntax(const char *s, ssize_t *pos);
static ssize_t tokenizeDigits(const char *s, ssize_t *pos);

static size_t getIndexVar(const char *var_name, const int len);

static node_t* getTree(ssize_t n_tokens);
static node_t*   getOp(int *pos);

ssize_t parseString(const char *s) {
    assert(s);
    
    ssize_t n_tokens = tokenizeString(s);
    if (n_tokens <= 0) {
        printfError("Syntax error at %zd: %.20s\n", -n_tokens, s - n_tokens);
        return n_tokens;
        // TODO: убрать это ^^^ в main
    } else {
        logOK("Success tokenizing, n_tokens = %zd", n_tokens);
    }

    node_t* ans = getTree(n_tokens);

    return 0;
}

static ssize_t tokenizeString(const char *s) {
    assert(s);

    ssize_t pos = 0;
    logInfo("now s: %.40s\n", s + pos);
    
    ssize_t n_tokens = 0;

    while (s[pos] != '\0') {
        if (isspace(s[pos])) clearSpaces(s, &pos);
        
        ssize_t ans = -1;

        if (isalpha(s[pos]))      ans = tokenizeWord(s, &pos);
        else if (isdigit(s[pos])) ans = tokenizeDigits(s, &pos);
        else if (s[pos] != '\0')  ans = tokenizeSyntax(s, &pos);
        else                      ans = -pos;

        if (ans < 0) { 
            return -ans;
        }

        logInfo("now s: %.40s\n", s + pos);
        n_tokens++;
    }

    LOG("names: %zd", GLOBAL_NAMES_NOW);
    for (size_t i = 0; i < GLOBAL_NAMES_NOW; i++) {
        LOG("%zd - [%.*s] len = %d", 
            GLOBAL_NAMES_TABLE[i].index,
            GLOBAL_NAMES_TABLE[i].len,
            GLOBAL_NAMES_TABLE[i].s,
            GLOBAL_NAMES_TABLE[i].len
        );
    }

    LOG("\nn_tokens: %zu", n_tokens);

    for (ssize_t i = 0; i < n_tokens; i++) {
        LOG("token = {");
        switch (GLOBAL_NODES_ARRAY[i].type) {
            case NODE_TYPE_SYNTAX: 
                LOG("    type = syntax");
                LOG("    data = %d", GLOBAL_NODES_ARRAY[i].data.synt);
                break;
            case NODE_TYPE_CONST:
                LOG("    type = const");  
                LOG("    data = %ld", GLOBAL_NODES_ARRAY[i].data.value);
                break;
            case NODE_TYPE_VAR:
                LOG("    type = var");    
                LOG("    data = %zd", GLOBAL_NODES_ARRAY[i].data.var);
                break;
            default:
                LOG("    type = ?????");
                LOG("    data = ????? hz");
                break;
        }
        LOG("}");
    }

    return n_tokens;
}

static void clearSpaces(const char *s, ssize_t *pos) {
    logInfo("clearSpaces");
    assert(s);
    assert(pos);

    while (isspace(s[*pos])) (*pos)++;
}

static size_t getIndexVar(const char *var_name, const int len) {
    assert(var_name);

    for (size_t i = 0; i < GLOBAL_NAMES_NOW; i++) {
        if (!strncmp(GLOBAL_NAMES_TABLE[i].s, var_name, GLOBAL_NAMES_TABLE[i].len)) return i;
    }

    GLOBAL_NAMES_TABLE[GLOBAL_NAMES_NOW] = (name_pair){strdup(var_name), len, GLOBAL_NAMES_NOW};
    GLOBAL_NAMES_NOW++;

    return GLOBAL_NAMES_NOW - 1;
}

static ssize_t tokenizeWord(const char *s, ssize_t *pos) {
    logInfo("tokenizeWord");
    assert(s);
    assert(pos);

    int len = 0;
    const char *word = s + *pos;
    while (isalpha(s[*pos]) || isdigit(s[*pos])) {
        (*pos)++;
        len++;
    }

    logInfo("now word: [%.*s]", len, word);

    for (ssize_t i = 0; i < STATIC_LEN(grammar_words); i++) {
        if (IS_PREFIX(grammar_words[i].s, word)) {
            logOK("parsed as system word %.*s", len, word);
            GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_SYNTAX(grammar_words[i].op, NULL, NULL);
            GLOBAL_ARRAY_POS++;
            return *pos;
        }
    }

    GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_VAR(getIndexVar(word, len));
    GLOBAL_ARRAY_POS++;
    return *pos;

    return -(*pos);
}

static ssize_t tokenizeSyntax(const char *s, ssize_t *pos) {
    logInfo("tokenizeSyntax");
    assert(s);
    assert(pos);
    
    const char *s_now = s + *pos;

    for (ssize_t i = 0; i < STATIC_LEN(grammar_syntax); i++) {
        if (IS_PREFIX(grammar_syntax[i].s, s_now)) {
            GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_SYNTAX(grammar_syntax[i].op, NULL, NULL);
            GLOBAL_ARRAY_POS++;
            *pos += strlen(grammar_syntax[i].s);
            return *pos;
        }
    } 

    return -(*pos);
}

static ssize_t tokenizeDigits(const char *s, ssize_t *pos) {
    logInfo("tokenizeDigits");
    assert(s);
    assert(pos);

    char *new_s = NULL;
    long num = strtol(s + *pos, &new_s, 10);

    ssize_t shift = new_s - s - *pos;
    if (shift <= 0) return -(*pos);

    GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_CONST(num);
    GLOBAL_ARRAY_POS++;
    (*pos) += shift;
    return *pos;
}


static node_t* getTree(ssize_t n_tokens) {
    int pos = 0;
    node_t *ans = getOp(&pos);
    if (pos != n_tokens) return NULL;
    return ans;
}

static node_t* getOp(int *pos) {
    assert(pos);

    node_t *word = getSystemWord(*pos);
    if (word == NULL) {
        return NULL;
    }
    
}
