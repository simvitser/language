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

static var_table_data GLOBAL_VARS_TABLE[10000]  = {};
static node_t*        GLOBAL_FUNCS_TABLE[10000] = {};


static node_t    GLOBAL_NODES_ARRAY[10000] = {};
static name_pair GLOBAL_NAMES_TABLE[10000] = {};
static size_t    GLOBAL_NAMES_NOW = 0;
static size_t    GLOBAL_ARRAY_POS = 0;

#define syntaxErrorParse(pos, expected, get) \
        printfError("Syntax error at pos: %zd, expected: %s get: %s in function %s\n", \
                    pos, \
                    getStringSyntax(expected), \
                    getStringSyntax(get), \
                    __PRETTY_FUNCTION__);

#define syntaxErrorAtPos(pos) printfError("Syntax error at pos: %zd in function %s\n", pos, __PRETTY_FUNCTION__);

#define parseOneSyntaxToken(token) \
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])) { \
        return PARSER_SYNTAX_ERROR; \
    } \
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != token) { \
        syntaxErrorParse(*pos, token, GLOBAL_NODES_ARRAY[*pos].data.synt); \
        return PARSER_SYNTAX_ERROR; \
    } \
    *pos += 1;

#define TRY_PARSE_WORD(word) \
    er = get##word(pos, context); \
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

static parser_error_t   getLines(ssize_t *pos, node_t **context);
static parser_error_t      getOp(ssize_t *pos, node_t **context);
static parser_error_t    getWord(ssize_t *pos, node_t **context);
static parser_error_t getInitVar(ssize_t *pos, node_t **context);
static parser_error_t   getAsign(ssize_t *pos, node_t **context);
static parser_error_t      getIf(ssize_t *pos, node_t **context);
static parser_error_t   getWhile(ssize_t *pos, node_t **context);
static parser_error_t     getOut(ssize_t *pos, node_t **context);
static parser_error_t      getIn(ssize_t *pos, node_t **context);
static parser_error_t     getDef(ssize_t *pos, node_t **context);
static parser_error_t    getCall(ssize_t *pos, node_t **context);
static parser_error_t  getRet(ssize_t *pos, node_t **context);


static parser_error_t      getMath(ssize_t *pos, node_t **context);
static parser_error_t       getAdd(ssize_t *pos, node_t **context);
static parser_error_t       getMul(ssize_t *pos, node_t **context);
static parser_error_t     getPower(ssize_t *pos, node_t **context);
static parser_error_t  getLessMore(ssize_t *pos, node_t **context);
static parser_error_t  getBrackets(ssize_t *pos, node_t **context);

static parser_error_t  getNum(ssize_t *pos, node_t **context);
static parser_error_t  getVar(ssize_t *pos, node_t **context);



static node_t   *op2asm(node_t* node, FILE *file);
static node_t *func2asm(size_t name, node_t* node, FILE *file);
static node_t *math2asm(node_t* node, FILE *file);



ssize_t parseString(const char *s, FILE *file) {
    assert(s);
    
    ssize_t n_tokens = tokenizeString(s);
    if (n_tokens <= 0) {
        printfError("Syntax error at %zd: %.20s\n", -n_tokens, s - n_tokens);
        return n_tokens;
    } else {
        logOK("Success tokenizing, n_tokens = %zd", n_tokens);
    }

    node_t* ans = getTree(n_tokens);
    treeDump(ans);
    for (size_t i = 0; i < STATIC_LEN(GLOBAL_FUNCS_TABLE); i++) {
        if (GLOBAL_FUNCS_TABLE[i]) treeDump(GLOBAL_FUNCS_TABLE[i]);
    }

    if (!ans) return -1;
    
    logOK("Success parsing");

    node_t *err_node = op2asm(ans, file);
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

static ssize_t tokenizeString(const char *s) {
    assert(s);

    ssize_t pos = 0;
    logInfo("now s: %.40s\n", s + pos);
    
    ssize_t n_tokens = 0;

    while (s[pos] != '\0') {
        clearSpaces(s, &pos);
        if (s[pos] == '\0') break;
        
        ssize_t ans = -1;

        if (isalpha(s[pos]))      ans = tokenizeWord(s, &pos);
        else if (isdigit(s[pos]) || s[pos] == '-' && isdigit(s[pos + 1])) ans = tokenizeDigits(s, &pos);
        else if (s[pos] != '\0')  ans = tokenizeSyntax(s, &pos);
        else                      ans = -pos;

        if (ans < 0) { 
            return ans;
        }

        logInfo("now s: %.40s\n", s + pos);
        n_tokens++;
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

    LOG("\nn_tokens: %zu", n_tokens);

    for (ssize_t i = 0; i < n_tokens; i++) {
        logToken(i);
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
    double num = strtod(s + *pos, &new_s);
    printf("parsed num = %lg\n", num);

    ssize_t shift = new_s - s - *pos;
    if (shift <= 0) return -(*pos);

    GLOBAL_NODES_ARRAY[GLOBAL_ARRAY_POS] = NEW_STATIC_CONST(num);
    GLOBAL_ARRAY_POS++;
    (*pos) += shift;
    return *pos;
}





const char *getStringSyntax(syntax_t val) {
    if (val <= SYNTAX_END) {
        for (size_t i = 0; i < STATIC_LEN(grammar_syntax); i++) {
            if (grammar_syntax[i].op == val) return grammar_syntax[i].s;
        }
        return NULL;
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

static parser_error_t getLines(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    node_t *ans    = NULL;
    node_t *op_now = NULL;

    while (1) {
        bool parsed = true;
        parser_error_t er = getOp(pos, context);

        switch (er) {
            case PARSER_OK:
                if (ans == NULL) {
                    ans = GLOBAL_NODES_ARRAY + *pos;
                } else {
                    op_now->right = GLOBAL_NODES_ARRAY + *pos;
                }
                op_now = GLOBAL_NODES_ARRAY + *pos;
                op_now->left = *context;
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

    *context = ans;
    return PARSER_OK;
}

static parser_error_t getOp(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = getWord(pos, context);
    switch (er) {
        case PARSER_OK:
            return PARSER_OK;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    er = getInitVar(pos, context);
    switch (er) {
        case PARSER_OK:
            return PARSER_OK;
        case PARSER_NOT_MINE:
            break;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }

    er = getAsign(pos, context);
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

static parser_error_t getWord(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = PARSER_SYNTAX_ERROR;
   
    TRY_PARSE_WORD(If);
    TRY_PARSE_WORD(While);
    TRY_PARSE_WORD(Out);
    TRY_PARSE_WORD(In);
    TRY_PARSE_WORD(Def);
    TRY_PARSE_WORD(Call);
    TRY_PARSE_WORD(Ret);

    return PARSER_NOT_MINE;
}

static parser_error_t getIf(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'if'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))           return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_IF) return PARSER_NOT_MINE;
    
    node_t *if_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);

    parser_error_t er = getMath(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    if_now->left = *context;

    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);

    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    if_now->right = *context;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    *context = if_now;
    return PARSER_OK;
}

static parser_error_t getWhile(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'while'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))              return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_WHILE) return PARSER_NOT_MINE;
    
    node_t *while_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);

    parser_error_t er = getMath(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    while_now->left = *context;

    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);

    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    while_now->right = *context;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    *context = while_now;
    return PARSER_OK;
}

static parser_error_t getOut(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'out'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_OUT) return PARSER_NOT_MINE;
    
    node_t *out_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getMath(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    out_now->left = *context;

    *context = out_now;
    return PARSER_OK;
}

static parser_error_t getIn(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'in'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_IN)  return PARSER_NOT_MINE;
    
    node_t *in_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    in_now->left = *context;

    *context = in_now;
    return PARSER_OK;
}

static parser_error_t getDef(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'def'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_DEF) return PARSER_NOT_MINE;
    
    node_t *def_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    
    GLOBAL_FUNCS_TABLE[(*context)->data.var] = def_now;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);
    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);
    // parse '{'
    parseOneSyntaxToken(SYNTAX_FLB);

    // parse lines
    er = getLines(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    def_now->right = *context;

    // parse '}'
    parseOneSyntaxToken(SYNTAX_FRB);

    node_t *root = def_now->right;
    while (root->right != NULL) root = root->right;
    if (root->left->data.synt != SYNTAX_RET) {
        syntaxErrorAtPos(*pos);
        return PARSER_SYNTAX_ERROR;
    }

    *context = def_now;
    return PARSER_OK;
}

static parser_error_t getCall(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'call'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))             return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_CALL) return PARSER_NOT_MINE;
    
    node_t *call_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
   
    call_now->left = *context;

    // parse '('
    parseOneSyntaxToken(SYNTAX_LB);
    // parse ')'
    parseOneSyntaxToken(SYNTAX_RB);
    
    *context = call_now;
    return PARSER_OK;
}

static parser_error_t getRet(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);
    
    logInfo("Try to parse ret from pos %zd", *pos);

    // parse 'ret'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_RET) return PARSER_NOT_MINE;
    
    node_t *ret_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    logOK("parsed ret from pos %zd", *pos);

    *context = ret_now;
    return PARSER_OK;
}

static parser_error_t getInitVar(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse 'var'
    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos]))            return PARSER_NOT_MINE;
    if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_VAR) return PARSER_NOT_MINE;
    
    node_t *var_now = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    parser_error_t er = getVar(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    var_now->left = *context;

    *context = var_now;
    return PARSER_OK;
}

static parser_error_t getAsign(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    // parse var
    parser_error_t er = getVar(pos, context);
    switch (er) {
        case PARSER_OK:
            break;
        case PARSER_NOT_MINE:
            return PARSER_NOT_MINE;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *var_now = *context;
    node_t *asign_now = GLOBAL_NODES_ARRAY + *pos;

    // parse '='
    parseOneSyntaxToken(SYNTAX_ASIGN); 
    
    er = getMath(pos, context);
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
    asign_now->right = *context;

    *context = asign_now;
    return PARSER_OK;
}

static parser_error_t getMath(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    return getLessMore(pos, context);
}

static parser_error_t getLessMore(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = getAdd(pos, context);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *context;

    if (!IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])) {
        return PARSER_OK;
    }
    if (GLOBAL_NODES_ARRAY[*pos].data.synt < SYNTAX_MORE_EQUAL || GLOBAL_NODES_ARRAY[*pos].data.synt > SYNTAX_EQUAL) {
        return PARSER_OK;
    }

    node_t *op_node = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;

    er = getAdd(pos, context);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node2 = *context;

    op_node->left  = node1;
    op_node->right = node2;
    
    *context = op_node;
    
    return PARSER_OK;
}

static parser_error_t getAdd(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = getMul(pos, context);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *context;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_ADD
            || GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_SUB) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getMul(pos, context);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *context;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *context = node1;
    else                 *context = op_node;
    return PARSER_OK;
}

static parser_error_t getMul(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = getPower(pos, context);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *context;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_MUL
            || GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_DIV) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getPower(pos, context);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *context;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *context = node1;
    else                 *context = op_node;
    return PARSER_OK;
}

static parser_error_t getPower(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = getBrackets(pos, context);
    switch (er) {
        case PARSER_OK: 
            break;
        case PARSER_NOT_MINE:
            syntaxErrorAtPos(*pos);
            return PARSER_SYNTAX_ERROR;
        case PARSER_SYNTAX_ERROR:
            return PARSER_SYNTAX_ERROR;
    }
    node_t *node1 = *context;
    node_t *op_node = NULL;
    while (IS_SYNTAX(&GLOBAL_NODES_ARRAY[*pos])
            && GLOBAL_NODES_ARRAY[*pos].data.synt == SYNTAX_POWER) {
        op_node = GLOBAL_NODES_ARRAY + *pos;
        *pos += 1;

        er = getBrackets(pos, context);
        switch (er) {
            case PARSER_OK: 
                break;
            case PARSER_NOT_MINE:
                syntaxErrorAtPos(*pos);
                return PARSER_SYNTAX_ERROR;
            case PARSER_SYNTAX_ERROR:
                return PARSER_SYNTAX_ERROR;
        }
        node_t *node2 = *context;

        op_node->left  = node1;
        op_node->right = node2;
        node1 = op_node;
    }
    
    if (op_node == NULL) *context = node1;
    else                 *context = op_node;
    return PARSER_OK;
}

static parser_error_t getBrackets(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    parser_error_t er = PARSER_SYNTAX_ERROR;
    switch (GLOBAL_NODES_ARRAY[*pos].type) {
        case NODE_TYPE_SYNTAX:
            if (GLOBAL_NODES_ARRAY[*pos].data.synt != SYNTAX_LB) return PARSER_NOT_MINE;
            parseOneSyntaxToken(SYNTAX_LB);
            er = getMath(pos, context);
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
        case NODE_TYPE_CONST:
            er = getNum(pos, context);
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
            er = getVar(pos, context);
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

static parser_error_t getNum(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);

    if (!IS_CONST(&GLOBAL_NODES_ARRAY[*pos])) return PARSER_NOT_MINE;
    *context = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    return PARSER_OK;
}

static parser_error_t getVar(ssize_t *pos, node_t **context) {
    assert(pos);
    assert(context);
    logInfo("Try to parse var from pos %zd", *pos);

    if (!IS_VAR(&GLOBAL_NODES_ARRAY[*pos])) return PARSER_NOT_MINE;
    *context = GLOBAL_NODES_ARRAY + *pos;
    *pos += 1;
    logOK("parsed var from pos %zd", *pos);
    return PARSER_OK;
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
            break; //TODO: области видимости
        }

        case SYNTAX_ASIGN: {
            node_t *ans = math2asm(op->right, file);
            if (ans) return ans;
            fprintf(file, "POP [%zd]\n", op->left->data.var);
            break;
        }

        case SYNTAX_IN: {
            fprintf(file, "IN\n");
            fprintf(file, "POP [%zd]\n", op->left->data.var);
            break;
        }

        case SYNTAX_OUT: {
            node_t *ans = math2asm(op->left, file);
            if (ans) return ans;
            fprintf(file, "OUT\n");
            break;
        }

        case SYNTAX_IF: {
            node_t *ans = math2asm(op->left,  file);
            if (ans) return ans;
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JE if%p\n", op);
            ans = op2asm(op->right, file);
            if (ans) return ans;
            fprintf(file, ":if%p\n", op);
            break;
        }

        case SYNTAX_WHILE: {
            fprintf(file, ":while1%p\n", op);
            node_t *ans = math2asm(op->left,  file);
            if (ans) return ans;
            fprintf(file, "PUSH 0\n");
            fprintf(file, "JE while2%p\n", op);
            ans = op2asm(op->right, file);
            if (ans) return ans;
            fprintf(file, "JMP while1%p\n", op);
            fprintf(file, ":while2%p\n", op);
            break;
        }

        case SYNTAX_CALL: fprintf(file, "CALL func%zd\n", op->left->data.var); break;

        case SYNTAX_RET: fprintf(file, "RET\n"); break;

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
        fprintf(file, "PUSH %lg\n", node->data.value);
        return NULL;
    }

    if (IS_VAR(node)) {
        fprintf(file, "PUSH [%zd]\n", node->data.var); //TODO: области видимости
        return NULL;
    }

    node_t *ans = NULL;

    ans = math2asm(node->left,  file);
    if (ans) return ans;
    if (node->right) ans = math2asm(node->right, file);
    if (ans) return ans;

    
    switch (node->data.synt) {
        case SYNTAX_ADD:   fprintf(file, "ADD\n");   return NULL;
        case SYNTAX_SUB:   fprintf(file, "SUB\n");   return NULL;
        case SYNTAX_MUL:   fprintf(file, "MUL\n");   return NULL;
        case SYNTAX_DIV:   fprintf(file, "DIV\n");   return NULL;
        case SYNTAX_POWER: fprintf(file, "POWER\n"); return NULL;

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
            fprintf(file, "JA 1more%p\n", node);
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
    fprintf(file, "\n:func%zd\n", name);
    node_t *err = op2asm(op, file);
    return err;
}
