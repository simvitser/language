#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <ctype.h>

#include "parser.h"
#include "syntax_const.h"
#include "common.h"
#include "log.h"

typedef struct {
    size_t index;
    size_t adress;
} var_table_data;

typedef enum {
    PARSER_SYNTAX_ERROR,
    PARSER_NOT_MINE,
    PARSER_OK
} parser_error_t;

#define MAX_LEN 10000

static size_t    GLOBAL_VARS_TABLE[MAX_LEN] = {};

static node_t*   GLOBAL_FUNCS_TABLE[MAX_LEN] = {};
static node_t    GLOBAL_NODES_ARRAY[MAX_LEN] = {};
static name_pair GLOBAL_NAMES_TABLE[MAX_LEN] = {};
static size_t    GLOBAL_NAMES_NOW = 0;
static size_t    GLOBAL_ARRAY_POS = 0;
static size_t    GLOBAL_FUNC_STACK_SIZE = 0;

static size_t    GLOBAL_SHIFT_WHEN_GENERATE_CODE = 0;

#define syntaxErrorParse(pos, expected, get) \
        printfError("Syntax error at pos: %zd, expected: %s get: %s in function %s\n", \
                    pos, \
                    getStringSyntax(expected), \
                    getStringSyntax(get), \
                    __PRETTY_FUNCTION__);

#define syntaxErrorAtPos(pos) printfError("Syntax error at pos: %zd in function %s\n", pos, __PRETTY_FUNCTION__);

#define parseOneSyntaxToken(token) \
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])) { \
        syntaxErrorAtPos(*pos); \
        return PARSER_SYNTAX_ERROR; \
    } \
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != token) { \
        syntaxErrorParse(*pos, token, GLOBAL_NODES_ARRAY[*pos].data.synt); \
        return PARSER_SYNTAX_ERROR; \
    } \
    *pos += 1;

#define RUN_PARSE_FUNC_AND_RETURN_IF_MINE(func) \
    er = func(pos, cur_node); \
    switch (er) { \
        case PARSER_OK: \
            return PARSER_OK; \
        case PARSER_NOT_MINE: \
            break; \
        case PARSER_SYNTAX_ERROR: \
            return PARSER_SYNTAX_ERROR; \
    }

static void logToken(ssize_t pos);

static ssize_t tokenizeString(const char *s);

static void       clearSpaces(const char *s, ssize_t *pos);
static ssize_t   tokenizeWord(const char *s, ssize_t *pos);
static ssize_t tokenizeSyntax(const char *s, ssize_t *pos);
static ssize_t tokenizeDigits(const char *s, ssize_t *pos);

static size_t getIndexVar(const char *var_name, const int len);

static node_t* getTree(ssize_t n_tokens);

static parser_error_t     getLines(ssize_t *pos, node_t **cur_node);
static parser_error_t        getOp(ssize_t *pos, node_t **cur_node);
static parser_error_t      getWord(ssize_t *pos, node_t **cur_node);
static parser_error_t   getInitVar(ssize_t *pos, node_t **cur_node);
static parser_error_t     getAsign(ssize_t *pos, node_t **cur_node);
static parser_error_t        getIf(ssize_t *pos, node_t **cur_node);
static parser_error_t     getWhile(ssize_t *pos, node_t **cur_node);
static parser_error_t       getOut(ssize_t *pos, node_t **cur_node);
static parser_error_t        getIn(ssize_t *pos, node_t **cur_node);
static parser_error_t       getDef(ssize_t *pos, node_t **cur_node);
static parser_error_t      getCall(ssize_t *pos, node_t **cur_node);
static parser_error_t       getRet(ssize_t *pos, node_t **cur_node);
static parser_error_t    getParams(ssize_t *pos, node_t **cur_node);
static parser_error_t getParamVars(ssize_t *pos, node_t **cur_node);
static parser_error_t       getDef(ssize_t *pos, node_t **cur_node);


static parser_error_t      getMath(ssize_t *pos, node_t **cur_node);
static parser_error_t       getAdd(ssize_t *pos, node_t **cur_node);
static parser_error_t       getMul(ssize_t *pos, node_t **cur_node);
static parser_error_t     getPower(ssize_t *pos, node_t **cur_node);
static parser_error_t  getLessMore(ssize_t *pos, node_t **cur_node);
static parser_error_t  getBrackets(ssize_t *pos, node_t **cur_node);

static parser_error_t  getNum(ssize_t *pos, node_t **cur_node);
static parser_error_t  getVar(ssize_t *pos, node_t **cur_node);


static node_t   *op2asm(node_t* node, FILE *file);
static node_t *func2asm(size_t name, node_t* node, FILE *file);
static node_t *math2asm(node_t* node, FILE *file);


static size_t getNFuncParams(size_t name) {
    assert(GLOBAL_FUNCS_TABLE[name]);
    
    node_t* f = GLOBAL_FUNCS_TABLE[name];
    
    if (f->left == NULL) return 0;
    size_t ans = 1;
    while (!IS_VAR(f->left)) {
        ans++;
        f = f->left;
    }
    return ans;
}

static size_t _getNFuncLocalVarsReq(node_t *node) {
    if (node == NULL) return 0;
    if (IS_SYNTAX(node) && node->data.synt == SYNTAX_VAR) return 1;
    return _getNFuncLocalVarsReq(node->left) + _getNFuncLocalVarsReq(node->right);
}

static size_t getNFuncLocalVars(size_t name) {
    assert(GLOBAL_FUNCS_TABLE[name]);
    
    node_t* f = GLOBAL_FUNCS_TABLE[name]; 
    return getNFuncParams(name) + _getNFuncLocalVarsReq(f);
}

ssize_t writeNode2asm(node_t *node, FILE *file) {
    assert(node);
    assert(file);

    treeDump(node);
    for (size_t i = 0; i < STATIC_LEN(GLOBAL_FUNCS_TABLE); i++) {
        if (GLOBAL_FUNCS_TABLE[i]) treeDump(GLOBAL_FUNCS_TABLE[i]);
    }

    if (!node) return -1;
    
    logOK("Success parsing");

    fprintf(file, "PUSH %zd\nPOP BX ; start of stack frame\n\n", GLOBAL_NAMES_NOW);

    node_t *err_node = op2asm(node, file);
    if (err_node) {
        printfError("Error at node %p\n", err_node);
        logError("Error at node %p\n", err_node);
        treeDump(err_node);
        return -1;
    }
    logOK("Successful asm");
    fprintf(file, "HLT\n");

    for (size_t i = 0; i < STATIC_LEN(GLOBAL_FUNCS_TABLE); i++) {
        if (GLOBAL_FUNCS_TABLE[i]) {
            node_t *err_node = func2asm(i, GLOBAL_FUNCS_TABLE[i], file);
            if (err_node) {
                printfError("Error at node %p\n", err_node);
                return -2;
            }
            logOK("Successful asm func named %.*s", getStringVar(i).len, getStringVar(i).s);
        }
    }
    return 1;
}


node_t* parseString(const char *s, FILE *file) {
    assert(s);
    
    ssize_t n_tokens = tokenizeString(s);
    if (n_tokens <= 0) {
        printfError("Syntax error at %zd: %.20s\n", -n_tokens, s - n_tokens);
        return NULL;
    } else {
        logOK("Success tokenizing, n_tokens = %zd", n_tokens);
    }

    node_t* ans = getTree(n_tokens);
    return ans;
}

static ssize_t tokenizeString(const char *s) {
    assert(s);

    ssize_t pos = 0;
    logInfo("now s: %.40s\n", s + pos);
    
    while (s[pos] != '\0') {
        clearSpaces(s, &pos);
        if (s[pos] == '\0') break;
        
        ssize_t ans = -1;

        if (isalpha(s[pos]) || s[pos] == '_' || isRussianLetter(s + pos))      ans = tokenizeWord(s, &pos);
        else if (isdigit(s[pos]) || s[pos] == '-' && isdigit(s[pos + 1])) ans = tokenizeDigits(s, &pos);
        else if (s[pos] != '\0')  ans = tokenizeSyntax(s, &pos);
        else                      ans = -pos;

        if (ans < 0) { 
            return ans;
        }

        logInfo("now s: %.40s\n", s + pos);
    }

    LOG("Parsed s: %s", s);

    LOG("names: %zd", GLOBAL_NAMES_NOW);
    for (size_t i = 0; i < GLOBAL_NAMES_NOW; i++) {
        LOG("%zd - [%.*s] len = %d", 
            GLOBAL_NAMES_TABLE[i].index,
            GLOBAL_NAMES_TABLE[i].len,
            GLOBAL_NAMES_TABLE[i].s,
            GLOBAL_NAMES_TABLE[i].len
        );
    }

    LOG("\nn_tokens: %zu", GLOBAL_ARRAY_POS);

    for (ssize_t i = 0; i < GLOBAL_ARRAY_POS; i++) {
        logToken(i);
    }

    return GLOBAL_ARRAY_POS;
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
        if (len == GLOBAL_NAMES_TABLE[i].len && !strncmp(GLOBAL_NAMES_TABLE[i].s, var_name, GLOBAL_NAMES_TABLE[i].len)) return i;
    }

    GLOBAL_NAMES_TABLE[GLOBAL_NAMES_NOW] = (name_pair){var_name, len, GLOBAL_NAMES_NOW};
    GLOBAL_NAMES_NOW++;

    return GLOBAL_NAMES_NOW - 1;
}

static ssize_t tokenizeWord(const char *s, ssize_t *pos) {
    logInfo("tokenizeWord");
    assert(s);
    assert(pos);

    int len = 0;
    const char *word = s + *pos;
    while (isalpha(s[*pos]) || isdigit(s[*pos]) || s[*pos] == '_' || isRussianLetter(s + *pos)) {
        if (isalpha(s[*pos]) || isdigit(s[*pos]) || s[*pos] == '_') {
            (*pos)++;
            len++;
        } else {
            *pos += 2;
            len += 2;
        }
    }

    logInfo("now word: [%.*s], len = %d", len, word, len);

    for (ssize_t i = 0; i < STATIC_LEN(grammar_words); i++) {
        if (len == strlen(grammar_words[i].s) && !strncmp(grammar_words[i].s, word, len)) {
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
            logOK("Success parsed %s", grammar_syntax[i].s);
            // logToken(GLOBAL_ARRAY_POS);
            GLOBAL_ARRAY_POS++;
            if (grammar_syntax[i].op == SYNTAX_FRB) {
                GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_SYNTAX(SYNTAX_END, NULL, NULL);
                GLOBAL_ARRAY_POS++;
            }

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
    double num = strtod(s + *pos, &new_s);
    printf("parsed num = %lg\n", num);

    ssize_t shift = new_s - s - *pos;
    if (shift <= 0) return -(*pos);

    GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_CONST(num);
    GLOBAL_ARRAY_POS++;
    (*pos) += shift;
    return *pos;
}


const char *getStringSyntaxAlco(syntax_t val) {
    for (size_t i = 0; i < STATIC_LEN(grammar_syntax_ALCO); i++) {
        if (grammar_syntax_ALCO[i].op == val) return grammar_syntax_ALCO[i].s;
    }

    for (size_t i = 0; i < STATIC_LEN(grammar_words_ALCO); i++) {
        if (grammar_words_ALCO[i].op == val) return grammar_words_ALCO[i].s;
    }
    return NULL;
}

const char *getStringSyntax(syntax_t val) {
    for (size_t i = 0; i < STATIC_LEN(grammar_syntax); i++) {
        if (grammar_syntax[i].op == val) return grammar_syntax[i].s;
    }

    for (size_t i = 0; i < STATIC_LEN(grammar_words); i++) {
        if (grammar_words[i].op == val) return grammar_words[i].s;
    }
    return NULL;
}

name_pair getStringVar(size_t var) {
    return GLOBAL_NAMES_TABLE[var];
}

static void logToken(ssize_t pos) {
    LOG("token[%zd] = {", pos);
    switch (GLOBAL_NODES_ARRAY[pos].type) {
        case NODE_TYPE_SYNTAX: 
            LOG("    type = syntax");
            LOG("    data = %s[%d]", getStringSyntax(GLOBAL_NODES_ARRAY[pos].data.synt), GLOBAL_NODES_ARRAY[pos].data.synt);
            break;
        case NODE_TYPE_CONST:
            LOG("    type = const");  
            LOG("    data = %ld", GLOBAL_NODES_ARRAY[pos].data.value);
            break;
        case NODE_TYPE_VAR: {
            LOG("    type = var");
            name_pair var = getStringVar(GLOBAL_NODES_ARRAY[pos].data.var);
            LOG("    data = %.*s[var_%zu]", var.len, var.s, GLOBAL_NODES_ARRAY[pos].data.var);
            break;
        }
        default:
            LOG("    type = ?????");
            LOG("    data = ????? hz");
            break;
    }
    LOG("}");

}


static node_t* getTree(ssize_t n_tokens) {
    ssize_t pos = 0;
    node_t *ans = NULL;
    parser_error_t er = getLines(&pos, &ans);

    if (er != PARSER_OK) return NULL;
    if (pos != n_tokens) return NULL;
    
    return ans;
}

static parser_error_t getLines(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    node_t *ans    = NULL;
    node_t *op_now = NULL;

    while (1) {
        bool parsed = true;
        parser_error_t er = getOp(pos, cur_node);

        switch (er) {
            case PARSER_OK:
                if (ans == NULL) {
                    ans = GLOBAL_NODES_ARRAY + *pos;
                } else {
                    op_now->right = GLOBAL_NODES_ARRAY + *pos;
                }
                op_now = GLOBAL_NODES_ARRAY + *pos;
                op_now->left = *cur_node;
                break;
            case PARSER_NOT_MINE:
                parsed = false;
                break;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }

        if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])) {
            if (parsed) {
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            } else {
                break;
            }
        }
        if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_END) {
            if (parsed) {
                syntaxErrorParse(*pos, SYNTAX_END, GLOBAL_NODES_ARRAY[*pos].data.synt);
                return PARSER_SYNTAX_ERROR;
            } else {
                break;
            }
        }

        *pos += 1;
    }

    *cur_node = ans;
    return PARSER_OK;
}

static parser_error_t getOp(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = getWord(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            return PARSER_OK;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    er = getInitVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            return PARSER_OK;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    er = getAsign(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            return PARSER_OK;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    return PARSER_NOT_MINE;
}

static parser_error_t getWord(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = PARSER_SYNTAX_ERROR;
   
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getIf);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getWhile);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getOut);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getIn);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getDef);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getCall);
    RUN_PARSE_FUNC_AND_RETURN_IF_MINE(getRet);

    return PARSER_NOT_MINE;
}

static parser_error_t getIf(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'if'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))           return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_IF) return PARSER_NOT_MINE;
    
    node_t *if_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);

    parser_error_t er = getMath(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    if_now->left = *cur_node;

    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);

    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    if_now->right = *cur_node;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    *cur_node = if_now;
    return PARSER_OK;
}

static parser_error_t getWhile(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'while'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))              return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_WHILE) return PARSER_NOT_MINE;
    
    node_t *while_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);

    parser_error_t er = getMath(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    while_now->left = *cur_node;

    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);

    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    while_now->right = *cur_node;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    *cur_node = while_now;
    return PARSER_OK;
}

static parser_error_t getOut(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'out'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_OUT) return PARSER_NOT_MINE;
    
    node_t *out_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getMath(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    out_now->left = *cur_node;

    *cur_node = out_now;
    return PARSER_OK;
}

static parser_error_t getIn(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'in'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_IN)  return PARSER_NOT_MINE;
    
    node_t *in_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    in_now->left = *cur_node;

    *cur_node = in_now;
    return PARSER_OK;
}

static parser_error_t getDef(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'def'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_DEF) return PARSER_NOT_MINE;
    
    node_t *def_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    
    GLOBAL_FUNCS_TABLE[(*cur_node)->data.var] = def_now;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);
    er = getParamVars(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            def_now->left = *cur_node;
            break;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);
    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    def_now->right = *cur_node;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    node_t *root = def_now->right;
    while (root->right != NULL) root = root->right;
    if (root->left->data.synt != SYNTAX_RET) {
        syntaxErrorAtPos(*pos);
        return PARSER_SYNTAX_ERROR;
    }

    *cur_node = def_now;
    return PARSER_OK;
}

static parser_error_t getCall(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'call'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))             return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_CALL) return PARSER_NOT_MINE;
    
    node_t *call_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
   
    call_now->right = *cur_node;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);
    er = getParams(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            call_now->left = *cur_node;
            break;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);
    
    *cur_node = call_now;
    return PARSER_OK;
}

static parser_error_t getRet(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);
    
    logInfo("Try to parse ret from pos %zd", *pos);

    // parse 'ret'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_RET) return PARSER_NOT_MINE;
    
    node_t *ret_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    logOK("parsed ret from pos %zd", *pos);

    parser_error_t err = getMath(pos, cur_node);
    switch (err) {
        case PARSER_OK:
            ret_now->left = *cur_node;
            break;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    *cur_node = ret_now;
    return PARSER_OK;
}

static parser_error_t getInitVar(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse 'var'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_VAR) return PARSER_NOT_MINE;
    
    node_t *var_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    var_now->left = *cur_node;

    *cur_node = var_now;
    return PARSER_OK;
}

static parser_error_t getAsign(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    // parse var
    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *var_now = *cur_node;
    node_t *asign_now = GLOBAL_NODES_ARRAY + *pos;

    // parse '='
    parseOneSyntaxToken(SYNTAX_ASIGN); 
    
    er = getMath(pos, cur_node);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    asign_now->left  = var_now;
    asign_now->right = *cur_node;

    *cur_node = asign_now;
    return PARSER_OK;
}


static parser_error_t getParams(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);
    
    logInfo("Start parsing params of call func, cur_pos: \n");
    logToken(*pos);

    parser_error_t er = getMath(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_COMMA) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getMath(pos, cur_node);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *cur_node;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *cur_node = node1;
    else                 *cur_node = op_node;
    logOK("parsed params ok");
    return PARSER_OK;
}

static parser_error_t getParamVars(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = getVar(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_COMMA) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getVar(pos, cur_node);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *cur_node;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *cur_node = node1;
    else                 *cur_node = op_node;
    return PARSER_OK;
}



static parser_error_t getMath(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    return getLessMore(pos, cur_node);
}

static parser_error_t getLessMore(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = getAdd(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;

    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])) {
        return PARSER_OK;
    }
    if (GLOBAL_NODES_ARRAY[*pos].data.synt < SYNTAX_MORE_EQUAL || GLOBAL_NODES_ARRAY[*pos].data.synt > SYNTAX_EQUAL) {
        return PARSER_OK;
    }

    node_t *op_node = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    er = getAdd(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node2 = *cur_node;

    op_node->left  = node1;
    op_node->right = node2;
    
    *cur_node = op_node;
    
    return PARSER_OK;
}

static parser_error_t getAdd(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    logInfo("start parsing add");

    parser_error_t er = getMul(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_ADD
            || GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_SUB) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getMul(pos, cur_node);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *cur_node;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *cur_node = node1;
    else                 *cur_node = op_node;
    return PARSER_OK;
}

static parser_error_t getMul(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = getPower(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_MUL
            || GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_DIV) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getPower(pos, cur_node);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *cur_node;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *cur_node = node1;
    else                 *cur_node = op_node;
    return PARSER_OK;
}

static parser_error_t getPower(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = getBrackets(pos, cur_node);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *cur_node;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_POWER) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getBrackets(pos, cur_node);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *cur_node;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *cur_node = node1;
    else                 *cur_node = op_node;
    return PARSER_OK;
}

static parser_error_t getBrackets(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    parser_error_t er = PARSER_SYNTAX_ERROR;
    switch (GLOBAL_NODES_ARRAY[*pos].type) {
        case NODE_TYPE_SYNTAX:
            if (GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_LB) {
                parseOneSyntaxToken(SYNTAX_LB);
                er = getMath(pos, cur_node);
                switch (er) {
                    case PARSER_OK:
                        break;
                    case PARSER_NOT_MINE:
                        syntaxErrorAtPos(*pos);
                        return PARSER_SYNTAX_ERROR;
                    case PARSER_SYNTAX_ERROR:
                        return PARSER_SYNTAX_ERROR;
                }
                parseOneSyntaxToken(SYNTAX_RB);
                return PARSER_OK;
            }
            if (GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_CALL) {
                er = getCall(pos, cur_node);
                switch (er) {
                    case PARSER_OK:
                        break;
                    case PARSER_NOT_MINE:
                        syntaxErrorAtPos(*pos);
                        return PARSER_SYNTAX_ERROR;
                    case PARSER_SYNTAX_ERROR:
                        return PARSER_SYNTAX_ERROR;
                }
                return PARSER_OK;
            }
            return PARSER_NOT_MINE;

        case NODE_TYPE_CONST:
            er = getNum(pos, cur_node);
            switch (er) {
                case PARSER_OK:
                    return PARSER_OK;
                case PARSER_NOT_MINE:
                    syntaxErrorAtPos(*pos);
                    return PARSER_SYNTAX_ERROR;
                case PARSER_SYNTAX_ERROR:
                    return PARSER_SYNTAX_ERROR;
            }
        case NODE_TYPE_VAR:
            er = getVar(pos, cur_node);
            switch (er) {
                case PARSER_OK:
                    return PARSER_OK;
                case PARSER_NOT_MINE:
                    syntaxErrorAtPos(*pos);
                    return PARSER_SYNTAX_ERROR;
                case PARSER_SYNTAX_ERROR:
                    return PARSER_SYNTAX_ERROR;
            }
    }
    return PARSER_OK;
}

static parser_error_t getNum(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);

    if (!IS_CONST(&GLOBAL_NODES_ARRAY[*pos])) return PARSER_NOT_MINE;
    *cur_node = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    return PARSER_OK;
}

static parser_error_t getVar(ssize_t *pos, node_t **cur_node) {
    assert(pos);
    assert(cur_node);
    logInfo("Try to parse var from pos %zd", *pos);

    if (!IS_VAR(&GLOBAL_NODES_ARRAY[*pos])) return PARSER_NOT_MINE;
    *cur_node = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    logOK("parsed var from pos %zd", *pos);
    return PARSER_OK;
}


static node_t *callFunc2asm(node_t *node, FILE* file) {
    EMIT_COMMENT("now we start call func%zd\n", node->right->data.var);            
    node_t* f = node;

    if (f->left) {
        size_t i_param = 1;
        while (IS_SYNTAX(f->left) && f->left->data.synt == SYNTAX_COMMA) {
            node_t *ans = math2asm(f->left->right, file);
            if (ans) return ans;
            EMIT_COMMENT("pushing arg");
            EMIT_POP_BX_SHIFT("%zu", i_param + GLOBAL_FUNC_STACK_SIZE);
            EMIT_COMMENT("pushed arg");
            i_param++;
            f = f->left;
        }
        node_t *ans = math2asm(f->left, file);
        if (ans) return ans;
        
        EMIT_POP_BX_SHIFT("%zu", i_param + GLOBAL_FUNC_STACK_SIZE);
    }

    if (GLOBAL_FUNC_STACK_SIZE) {
        EMIT_BX_ADD("%zu", GLOBAL_FUNC_STACK_SIZE);
    }

    EMIT_CALL("func%zd", node->right->data.var);
    
    if (GLOBAL_FUNC_STACK_SIZE) {
        EMIT_BX_ADD("-%zu", GLOBAL_FUNC_STACK_SIZE);
    }

    return NULL;
}


static node_t *op2asm(node_t* node, FILE *file) {
    logInfo("start op2asm[%p]", node);
    assert(node);
    assert(file);
    assert(node->left);
    assert(IS_SYNTAX(node->left));
    assert(node->right == NULL || IS_SYNTAX(node->right));

    node_t *op = node->left;
    
    switch (op->data.synt) {
        case SYNTAX_VAR: {
            if (IS_VAR(op->left)) {
                name_pair tmp = getStringVar(op->left->data.var);
                EMIT_COMMENT("var %.*s, id = %zu", tmp.len, tmp.s, GLOBAL_NAMES_NOW);
                GLOBAL_VARS_TABLE[op->left->data.var] = GLOBAL_NAMES_NOW;
                GLOBAL_NAMES_NOW++;
                break;
            } else {
                name_pair tmp = getStringVar(op->left->left->data.var);
                EMIT_COMMENT("var %.*s, id = %zu", tmp.len, tmp.s, GLOBAL_NAMES_NOW);
                GLOBAL_VARS_TABLE[op->left->left->data.var] = GLOBAL_NAMES_NOW;
                GLOBAL_NAMES_NOW++;
                break;
            }
        }

        case SYNTAX_ASIGN: {
            node_t *ans = math2asm(op->right, file);
            if (ans) return ans;
            EMIT_COMMENT("... = ... (asign)");
            if (GLOBAL_VARS_TABLE[op->left->data.var]) {
                EMIT_POP_BX_SHIFT("%zd", GLOBAL_VARS_TABLE[op->left->data.var])
            } else {
                EMIT_POP("[%zd]", op->left->data.var);
            }
            break;
        }

        case SYNTAX_IN: {
            EMIT_IN();
            if (GLOBAL_VARS_TABLE[op->left->data.var]) {
                EMIT_POP_BX_SHIFT("%zd", GLOBAL_VARS_TABLE[op->left->data.var])
            } else {
                EMIT_POP("[%zd]", op->left->data.var);
            }
            // fprintf(file, "IN\n");
            // fprintf(file, "POP [%zd]\n", op->left->data.var);
            break;
        }

        case SYNTAX_OUT: {
            node_t *ans = math2asm(op->left, file);
            if (ans) return ans;
            EMIT_OUT();
            break;
        }

        case SYNTAX_IF: {
            node_t *ans = math2asm(op->left,  file);
            if (ans) return ans;
            EMIT_PUSH("0");
            EMIT_JE("if%p", op);
            ans = op2asm(op->right, file);
            if (ans) return ans;
            EMIT_TAG("if%p", op);
            break;
        }

        case SYNTAX_WHILE: {
            EMIT_TAG("while1%p", op);
            node_t *ans = math2asm(op->left,  file);
            if (ans) return ans;
            EMIT_PUSH("0");
            EMIT_JE("while2%p", op);
            ans = op2asm(op->right, file);
            if (ans) return ans;
            EMIT_JMP("while1%p", op);
            EMIT_TAG("while2%p", op);
            break;
        }

        case SYNTAX_CALL: {
            node_t *ans = callFunc2asm(op, file);
            if (ans) return ans;
            break;
        }

        case SYNTAX_RET: 
            if (op->left) {
                node_t *ans = math2asm(op->left, file);
                if (ans) return ans;

                EMIT_POP("AX");
            }
            EMIT_RET();
            break;

        case SYNTAX_DEF: break;

        default: return node;
    }

    if (node->right) return op2asm(node->right, file);
    return NULL;
}

static node_t *math2asm(node_t* node, FILE *file) {
    assert(node);
    assert(file);

    if (IS_CONST(node)) {
        // fprintf(file, "PUSH %lg\n", node->data.value);
        EMIT_PUSH("%lg", node->data.value);
        return NULL;
    }

    if (IS_VAR(node)) {
        // fprintf(file, "PUSH [%zd]\n", node->data.var);
        if (GLOBAL_VARS_TABLE[node->data.var]) {
            EMIT_PUSH_BX_SHIFT("%zd", GLOBAL_VARS_TABLE[node->data.var]);
            EMIT_COMMENT("%.*s\n", getStringVar(node->data.var).len, getStringVar(node->data.var).s);
        } else {
            EMIT_COMMENT("found global var");
            EMIT_PUSH("[%zd]", node->data.var);
        }
        return NULL;
    }

    if (node->data.synt == SYNTAX_CALL) {
        node_t *ans = callFunc2asm(node, file);
        if (ans) return ans;
        EMIT_PUSH("AX");
        return NULL;
    }

    node_t *ans = NULL;

    ans = math2asm(node->left,  file);
    if (ans) return ans;
    if (node->right) ans = math2asm(node->right, file);
    if (ans) return ans;

    
    switch (node->data.synt) {
        case SYNTAX_ADD:   EMIT_ADD();   return NULL;
        case SYNTAX_SUB:   EMIT_SUB();   return NULL;
        case SYNTAX_MUL:   EMIT_MUL();   return NULL;
        case SYNTAX_DIV:   EMIT_DIV();   return NULL;
        case SYNTAX_POWER: EMIT_POWER(); return NULL;

        case SYNTAX_MORE_EQUAL: {
            fprintf(file, "JAE 1more%p\n", node);
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2more%p\n", node);
            fprintf(file, ":1more%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2more%p\n", node);
            return NULL;
        }

        case SYNTAX_LESS_EQUAL: {
            fprintf(file, "JBE 1less%p\n", node);
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2less%p\n", node);
            fprintf(file, ":1less%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2less%p\n", node);
            return NULL;
        }

        case SYNTAX_MORE: {
            fprintf(file, "JA 1more%p\n", node); //TODO: Emit()
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2more%p\n", node);
            fprintf(file, ":1more%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2more%p\n", node);
            return NULL;
        }

        case SYNTAX_LESS: {
            fprintf(file, "JB 1less%p\n", node);
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2less%p\n", node);
            fprintf(file, ":1less%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2less%p\n", node);
            return NULL;
        }

        case SYNTAX_NOT_EQUAL: {
            fprintf(file, "JNE 1neq%p\n", node);
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2neq%p\n", node);
            fprintf(file, ":1neq%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2neq%p\n", node);
            return NULL;
        }

        case SYNTAX_EQUAL: {
            fprintf(file, "JE 1eq%p\n", node);
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JMP 2eq%p\n", node);
            fprintf(file, ":1eq%p\n", node);
            fprintf(file, "PUSH 1\n");
            fprintf(file, ":2eq%p\n", node);
            return NULL;
        }
 
        default:
            printfError("at math2asm unknow operation type %d\n", node->data.synt);
            return node;
    } 
}

static node_t *func2asm(size_t name, node_t* node, FILE *file) {
    logInfo("start func2asm[%p]", node);
    assert(node);
    assert(file);
    assert(IS_SYNTAX(node));
    assert(node->data.synt == SYNTAX_DEF);
    assert(node->right);
    assert(IS_SYNTAX(node->right));

    node_t *op = node->right;
    memset(GLOBAL_VARS_TABLE, 0, MAX_LEN * sizeof(GLOBAL_VARS_TABLE[0]));
    GLOBAL_NAMES_NOW = getNFuncParams(name) + 1;
    GLOBAL_FUNC_STACK_SIZE = getNFuncLocalVars(name);

    size_t i_param = 1;
    node_t* f = GLOBAL_FUNCS_TABLE[name];
    
    if (f->left) {
        while (IS_SYNTAX(f->left) && f->left->data.synt == SYNTAX_COMMA) {
            GLOBAL_VARS_TABLE[f->left->right->data.synt] = i_param;
            i_param++;
            f = f->left;
        }
        GLOBAL_VARS_TABLE[f->left->data.synt] = i_param;
    } 

    name_pair f_name = getStringVar(name);
    EMIT_COMMENT("\n ; this is func named %.*s, k_params: %zu, sz(stack): %zu", f_name.len, f_name.s, GLOBAL_NAMES_NOW - 1, GLOBAL_FUNC_STACK_SIZE);
    EMIT_TAG("func%zu", name);
    node_t *err = op2asm(op, file);
    return err;
}



void treeWrite(node_t* node, node_t* parent, FILE *file) {
    assert(file);

    if (!node) {
        return;
    }
    
    if (IS_CONST(node)) {
        fprintf(file, "%lg", node->data.value);
        return;
    }

    if (IS_VAR(node)) {
        name_pair name = getStringVar(node->data.var);
        fprintf(file, "%.*s", name.len, name.s);
        return;
    }

    switch (node->data.synt) {
        case SYNTAX_VAR:
            if (IS_VAR(node->left)) {
                name_pair name = getStringVar(node->left->data.var);
                printf("test %.*s\n", name.len, name.s);
                fprintf(file, "var(=(%.*s)(0))()", name.len, name.s);
                return;
            }
            break;
        case SYNTAX_CALL: {
            if (!(IS_SYNTAX(parent) && parent->data.synt == SYNTAX_END)) {
                fprintf(file, ";(");
            }
            fprintf(file, "call(");
            treeWrite(node->right, node, file);
            fprintf(file, ")(");
            if (node->left) {
                fprintf(file, ";(");
                treeWrite(node->left, node, file);
                fprintf(file, ")()");
            }
            fprintf(file, ")()");
            if (!(IS_SYNTAX(parent) && parent->data.synt == SYNTAX_END)) {
                fprintf(file, ")()");
            }
            return;
        }
        case SYNTAX_DEF: {
            for (size_t i = 0; i < STATIC_LEN(GLOBAL_FUNCS_TABLE); i++) {
                if (GLOBAL_FUNCS_TABLE[i] == node) {
                    name_pair f = getStringVar(i);
                    fprintf(file, "def(%.*s)(", f.len, f.s);
                    if (node->left) {
                        fprintf(file, "var(");
                        treeWrite(node->left, node, file);
                        fprintf(file, ")()");
                    }
                    fprintf(file, ")(");
                    treeWrite(node->right, node, file);
                    fprintf(file, ")");
                    return;
                }
            }
            fprintf(file, "\nERROR DEF\n\n\n");
            return;
        }
        default: break; 
    }
    const char *s = getStringSyntax(node->data.synt);
    fprintf(file, "%s(", s);
    treeWrite(node->left, node, file);
    fprintf(file, ")(");
    treeWrite(node->right, node, file);
    fprintf(file, ")");
}

node_t* treeRead(const char *s, int *pos) {
    assert(s);
    assert(pos);

    logInfo("start\n");

    if (isdigit(s[*pos]) || s[*pos] == '-' && isdigit(s[*pos + 1])) {
        char *ptr = NULL;
        double n = strtod(s + *pos, &ptr);
        logInfo("get n = %lg s[%.10s], shift = %zu\n", n, s + *pos, ptr - s - *pos);
        *pos += ptr - s - *pos;
        logInfo("new s[%.10s]\n", s + *pos);
        return NEW_CONST(n);
    }

    const char *word = s + *pos;
    int len = 0;

    while (word[len] != ')' && word[len] != '(' && word[len] != '\n') len++;
    if (!len) {
        logInfo("get ()\n");
        return NULL;
    }
    *pos += len;
    logInfo("word = %.*s\n", len, word);

    node_t *node = NULL;
 

    for (size_t i = 0; i < STATIC_LEN(grammar_syntax_C); i++) {
        if (len == strlen(grammar_syntax_C[i].s) && !strncmp(grammar_syntax_C[i].s, word, len)) {
            node = NEW_SYNTAX(grammar_syntax_C[i].op, NULL, NULL);
            break;
        }
    }

    if (!node) {
        for (size_t i = 0; i < STATIC_LEN(grammar_words_C); i++) {
            if (len == strlen(grammar_words_C[i].s) && !strncmp(grammar_words_C[i].s, word, len)) {
                node = NEW_SYNTAX(grammar_words_C[i].op, NULL, NULL);
                break;
            }
        }
    }
    if (!node) {
        size_t var = getIndexVar(word, len);
        return NEW_VAR(var);
    }

    if (IS_SYNTAX(node)) {
        switch (node->data.synt) {
            case SYNTAX_CALL:
                logInfo("%c == (\n", s[(*pos)++]);
                word = s + *pos;
                len = 0;
                while (word[len] != ')' && word[len] != '(' && word[len] != '\n') len++;
                if (!len) {
                    printf("get ()\n");
                    return NULL;
                }
                *pos += len;
                logInfo("func name = %.*s\n", len, word);
                logInfo("%c == )\n", s[(*pos)++]);
                node->right = NEW_VAR(getIndexVar(word, len));
                logInfo("%c == (\n", s[(*pos)++]);
                node->left = treeRead(s, pos); // because of format
                logInfo("end parse func at call\n");
                logInfo("%c == )\n", s[(*pos)++]);
                logInfo("%c == (\n", s[(*pos)++]);
                logInfo("%c == )\n", s[(*pos)++]);
                return node;
            case SYNTAX_DEF:
                logInfo("%c == (\n", s[(*pos)++]);
                word = s + *pos;
                len = 0;
                while (word[len] != ')' && word[len] != '(' && word[len] != '\n') len++;
                if (!len) {
                    logInfo("get ()\n");
                    return NULL;
                }
                *pos += len;

                logInfo("func name = %.*s\n", len, word);
                logInfo("%c == )\n", s[(*pos)++]);

                GLOBAL_FUNCS_TABLE[getIndexVar(word, len)] = node;
                logInfo("%c == (\n", s[(*pos)++]);
                node->left = treeRead(s, pos);
                logInfo("%c == )\n", s[(*pos)++]);
                logInfo("%c == (\n", s[(*pos)++]);
                node->right = treeRead(s, pos);
                logInfo("%c == )\n", s[(*pos)++]);
                logInfo("end parse func\n");
                return node;
            default:
                break;
        }
    }

    logInfo("%c == (\n", s[(*pos)++]);
    node_t *left = treeRead(s, pos);
    logInfo("%c == )\n", s[(*pos)++]);
    logInfo("%c == (\n", s[(*pos)++]);
    node_t *right = treeRead(s, pos);
    logInfo("%c == )\n", s[(*pos)++]);

    node->left = left;
    node->right = right;

    return node;
}

node_t *fixTree(node_t *node, node_t *parent) {
    logInfo("start node %p\n", node);
    if (!node) return NULL;

    if (IS_SYNTAX(node)) {
        if (node->data.synt == SYNTAX_END && 
            IS_SYNTAX(node->left) && 
            node->left->data.synt == SYNTAX_CALL &&
            parent != NULL &&
            IS_SYNTAX(parent) &&
            parent->data.synt != SYNTAX_END)
        {
            logInfo("start optimize call\n");
            node_t *call = node->left;
            node->left = NULL;
            treeDestroy(node);
            return fixTree(call, parent);
        }
        if ((node->data.synt == SYNTAX_CALL || node->data.synt == SYNTAX_DEF) && node->left != NULL) {
            node_t *tmp = node->left->left;
            node->left->left = NULL;
            treeDestroy(node->left);
            node->left = tmp;
            node->right = fixTree(node->right, node);
            return node;
        }
    }

    node->left = fixTree(node->left, node);
    node->right = fixTree(node->right, node);

    return node;
}

void generateCode(node_t *node, FILE *file) {
    if (!node) return;

    if (IS_CONST(node)) {
        fprintf(file, "%lg", node->data.value);
        return;
    }
    if (IS_VAR(node)) {
        name_pair name = getStringVar(node->data.var);
        fprintf(file, "%.*s", name.len, name.s);
        return;
    }

    switch (node->data.synt) {
        case SYNTAX_IF:
        case SYNTAX_WHILE:
            fprintf(file, "%s %s", getStringSyntaxAlco(node->data.synt), getStringSyntaxAlco(SYNTAX_LB));
            generateCode(node->left, file);
            fprintf(file, "%s %s\n", getStringSyntaxAlco(SYNTAX_RB), getStringSyntaxAlco(SYNTAX_FLB));
            GLOBAL_SHIFT_WHEN_GENERATE_CODE++;
            generateCode(node->right, file);
            GLOBAL_SHIFT_WHEN_GENERATE_CODE--;
            fprintf(file, "%s\n", getStringSyntaxAlco(SYNTAX_FRB));
            return;
        case SYNTAX_OUT:
        case SYNTAX_IN:
        case SYNTAX_RET:
            fprintf(file, "%s ", getStringSyntaxAlco(node->data.synt));
            generateCode(node->left, file);
            return;
        case SYNTAX_DEF: {
            name_pair f = {};
            for (size_t i = 0; i < STATIC_LEN(GLOBAL_FUNCS_TABLE); i++) {
                if (GLOBAL_FUNCS_TABLE[i] == node) {
                    f = getStringVar(i);
                    break;
                }
            }
            fprintf(file, "\n%s %.*s%s", getStringSyntaxAlco(SYNTAX_DEF), f.len, f.s, getStringSyntaxAlco(SYNTAX_LB));
            generateCode(node->left, file);
            fprintf(file, "%s %s\n", getStringSyntaxAlco(SYNTAX_RB), getStringSyntaxAlco(SYNTAX_FLB));
            GLOBAL_SHIFT_WHEN_GENERATE_CODE++;
            generateCode(node->right, file);
            GLOBAL_SHIFT_WHEN_GENERATE_CODE--;
            fprintf(file, "%s\n\n", getStringSyntaxAlco(SYNTAX_FRB));
            return;
        }
        case SYNTAX_CALL: {
            name_pair f = getStringVar(node->right->data.var);
            fprintf(file, "%s %.*s%s", getStringSyntaxAlco(SYNTAX_CALL), f.len, f.s, getStringSyntaxAlco(SYNTAX_LB));
            generateCode(node->left, file);
            fprintf(file, "%s", getStringSyntaxAlco(SYNTAX_RB));
            return;
        }
        case SYNTAX_ASIGN:
            generateCode(node->left, file);
            fprintf(file, " %s ", getStringSyntaxAlco(SYNTAX_ASIGN));
            generateCode(node->right, file);
            return;
        case SYNTAX_END:
            for (size_t i = 0; i < GLOBAL_SHIFT_WHEN_GENERATE_CODE; i++) {
                fprintf(file, "    ");
            }
            generateCode(node->left, file);
            fprintf(file, " %s\n", getStringSyntaxAlco(SYNTAX_END));
            generateCode(node->right, file);
            return;
        case SYNTAX_COMMA:
            generateCode(node->left, file);
            fprintf(file, "%s ", getStringSyntaxAlco(SYNTAX_COMMA));
            generateCode(node->right, file);
            return;
        case SYNTAX_VAR:
            fprintf(file, "%s ", getStringSyntaxAlco(SYNTAX_VAR));
            if (IS_VAR(node->left)) generateCode(node->left, file);
            else                    generateCode(node->left->left, file);
            return;
        default:
            fprintf(file, "%s", getStringSyntaxAlco(SYNTAX_LB));
            generateCode(node->left, file);
            fprintf(file, "%s", getStringSyntaxAlco(SYNTAX_RB));
            fprintf(file, " %s ", getStringSyntaxAlco(node->data.synt));
            fprintf(file, "%s", getStringSyntaxAlco(SYNTAX_LB));
            generateCode(node->right, file);
            fprintf(file, "%s", getStringSyntaxAlco(SYNTAX_RB));
            return;
    }

}
