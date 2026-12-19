#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Buf;

static void die(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    fputs("stage0: ", stderr);
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
    va_end(arguments);
    exit(1);
}

static void buf_init(Buf *buffer) {
    buffer->data = NULL;
    buffer->len = 0;
    buffer->cap = 0;
}

static void buf_reserve(Buf *buffer, size_t extra) {
    if (buffer->len + extra + 1 > buffer->cap) {
        size_t capacity = buffer->cap == 0 ? 256 : buffer->cap;
        while (capacity < buffer->len + extra + 1) {
            capacity *= 2;
        }
        char *grown = realloc(buffer->data, capacity);
        if (grown == NULL) {
            die("out of memory");
        }
        buffer->data = grown;
        buffer->cap = capacity;
    }
}

static void buf_append(Buf *buffer, const char *text) {
    if (text == NULL) {
        return;
    }
    size_t length = strlen(text);
    buf_reserve(buffer, length);
    memcpy(buffer->data + buffer->len, text, length);
    buffer->len += length;
    buffer->data[buffer->len] = '\0';
}

static void buf_char(Buf *buffer, char character) {
    buf_reserve(buffer, 1);
    buffer->data[buffer->len] = character;
    buffer->len += 1;
    buffer->data[buffer->len] = '\0';
}

static void buf_printf(Buf *buffer, const char *format, ...) {
    va_list arguments;
    va_list copy;
    if (format == NULL) {
        die("null format string");
    }
    va_start(arguments, format);
    va_copy(copy, arguments);
    int length = vsnprintf(NULL, 0, format, arguments);
    va_end(arguments);
    if (length < 0) {
        die("formatting failed");
    }
    buf_reserve(buffer, (size_t)length);
    vsnprintf(buffer->data + buffer->len, (size_t)length + 1, format, copy);
    va_end(copy);
    buffer->len += (size_t)length;
}

typedef enum {
    T_EOF, T_INT, T_STR, T_IDENT,
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT,
    T_LT, T_GT, T_LE, T_GE, T_EQ, T_NE,
    T_AND, T_OR, T_BANG,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_LBRACKET, T_RBRACKET,
    T_COMMA, T_SEMI, T_COLON, T_ASSIGN, T_ARROW,
    T_KW_FUNGSI, T_KW_STATE, T_KW_INT, T_KW_JIKA, T_KW_SELAIN,
    T_KW_SELAMA, T_KW_KEMBALI, T_KW_TEKS, T_KW_BOOL, T_KW_BENAR, T_KW_SALAH,
    T_KW_STRUKTUR, T_KW_ENUM, T_DOT,
    T_KW_SERTAKAN, T_KW_EKSTERN, T_KW_PTR
} TokenKind;

typedef struct {
    TokenKind kind;
    int64_t ival;
    char *text;
    int line;
    int is_min_literal;
} Token;

typedef struct {
    Token *items;
    int count;
    int cap;
} TokenList;

static void token_push(TokenList *list, Token token) {
    if (list->count == list->cap) {
        int capacity = list->cap == 0 ? 128 : list->cap * 2;
        Token *grown = realloc(list->items, (size_t)capacity * sizeof(Token));
        if (grown == NULL) {
            die("out of memory");
        }
        list->items = grown;
        list->cap = capacity;
    }
    list->items[list->count] = token;
    list->count += 1;
}

typedef struct {
    const char *source;
    size_t position;
    size_t length;
    int line;
} Lexer;

static int is_letter(char character) {
    return (character >= 'a' && character <= 'z') ||
           (character >= 'A' && character <= 'Z') || character == '_';
}

static int is_digit(char character) {
    return character >= '0' && character <= '9';
}

static char *lex_identifier(Lexer *lexer) {
    size_t start = lexer->position;
    while (lexer->position < lexer->length) {
        char character = lexer->source[lexer->position];
        if (is_letter(character) || is_digit(character)) {
            lexer->position += 1;
        } else {
            break;
        }
    }
    size_t length = lexer->position - start;
    char *name = malloc(length + 1);
    if (name == NULL) {
        die("out of memory");
    }
    memcpy(name, lexer->source + start, length);
    name[length] = '\0';
    return name;
}

static int64_t lex_number(Lexer *lexer, int *is_min_literal) {
    uint64_t value = 0;
    size_t start = lexer->position;
    while (lexer->position < lexer->length &&
           is_digit(lexer->source[lexer->position])) {
        unsigned digit = (unsigned)(lexer->source[lexer->position] - '0');
        if (value > (UINT64_MAX - digit) / 10) {
            die("line %d: integer literal is too large", lexer->line);
        }
        value = value * 10 + digit;
        lexer->position += 1;
    }
    size_t length = lexer->position - start;
    *is_min_literal = 0;
    if (length == 19) {
        static const char min_literal[] = "9223372036854775808";
        if (strncmp(lexer->source + start, min_literal, length) == 0) {
            *is_min_literal = 1;
            return INT64_MIN;
        }
    }
    if (value > (uint64_t)INT64_MAX) {
        die("line %d: integer literal is out of range", lexer->line);
    }
    return (int64_t)value;
}

static char *lex_string(Lexer *lexer) {
    Buf decoded;
    buf_init(&decoded);
    lexer->position += 1;
    while (lexer->position < lexer->length) {
        char character = lexer->source[lexer->position];
        lexer->position += 1;
        if (character == '"') {
            if (decoded.data == NULL) {
                buf_append(&decoded, "");
            }
            return decoded.data;
        }
        if (character == '\n') {
            die("line %d: newline inside string literal", lexer->line);
        }
        if (character == '\\') {
            if (lexer->position >= lexer->length) {
                die("line %d: unterminated string literal", lexer->line);
            }
            char escape = lexer->source[lexer->position];
            lexer->position += 1;
            if (escape == 'n') {
                character = '\n';
            } else if (escape == 'r') {
                character = '\r';
            } else if (escape == 't') {
                character = '\t';
            } else if (escape == '\\') {
                character = '\\';
            } else if (escape == '"') {
                character = '"';
            } else {
                die("line %d: unsupported string escape", lexer->line);
            }
        }
        unsigned char byte = (unsigned char)character;
        if ((byte < 0x20 && byte != '\n' && byte != '\r' && byte != '\t') ||
            byte > 0x7e) {
            die("line %d: string must use printable ASCII", lexer->line);
        }
        buf_char(&decoded, character);
    }
    die("line %d: unterminated string literal", lexer->line);
    return NULL;
}

static Token *lex_all(const char *source, int *token_count) {
    Lexer lexer;
    lexer.source = source;
    lexer.position = 0;
    lexer.length = strlen(source);
    lexer.line = 1;
    TokenList list;
    list.items = NULL;
    list.count = 0;
    list.cap = 0;

    while (lexer.position < lexer.length) {
        char character = lexer.source[lexer.position];
        if (character == ' ' || character == '\t' || character == '\r') {
            lexer.position += 1;
            continue;
        }
        if (character == '\n') {
            lexer.line += 1;
            lexer.position += 1;
            continue;
        }
        if (character == '#') {
            while (lexer.position < lexer.length &&
                   lexer.source[lexer.position] != '\n') {
                lexer.position += 1;
            }
            continue;
        }
        Token token;
        token.kind = T_EOF;
        token.ival = 0;
        token.text = NULL;
        token.line = lexer.line;
        token.is_min_literal = 0;

        if (is_digit(character)) {
            token.kind = T_INT;
            token.ival = lex_number(&lexer, &token.is_min_literal);
        } else if (is_letter(character)) {
            char *name = lex_identifier(&lexer);
            if (strcmp(name, "fungsi") == 0) token.kind = T_KW_FUNGSI;
            else if (strcmp(name, "state") == 0) token.kind = T_KW_STATE;
            else if (strcmp(name, "int") == 0) token.kind = T_KW_INT;
            else if (strcmp(name, "jika") == 0) token.kind = T_KW_JIKA;
            else if (strcmp(name, "selain") == 0) token.kind = T_KW_SELAIN;
            else if (strcmp(name, "selama") == 0) token.kind = T_KW_SELAMA;
            else if (strcmp(name, "kembali") == 0) token.kind = T_KW_KEMBALI;
            else if (strcmp(name, "teks") == 0) token.kind = T_KW_TEKS;
            else if (strcmp(name, "bool") == 0) token.kind = T_KW_BOOL;
            else if (strcmp(name, "benar") == 0) token.kind = T_KW_BENAR;
            else if (strcmp(name, "salah") == 0) token.kind = T_KW_SALAH;
            else if (strcmp(name, "struktur") == 0) token.kind = T_KW_STRUKTUR;
            else if (strcmp(name, "enum") == 0) token.kind = T_KW_ENUM;
            else if (strcmp(name, "sertakan") == 0) token.kind = T_KW_SERTAKAN;
            else if (strcmp(name, "ekstern") == 0) token.kind = T_KW_EKSTERN;
            else if (strcmp(name, "ptr") == 0) token.kind = T_KW_PTR;
            else {
                token.kind = T_IDENT;
                token.text = name;
            }
            if (token.kind != T_IDENT) {
                free(name);
            }
        } else if (character == '"') {
            token.kind = T_STR;
            token.text = lex_string(&lexer);
        } else {
            lexer.position += 1;
            switch (character) {
            case '+': token.kind = T_PLUS; break;
            case '-':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '>') {
                    lexer.position += 1;
                    token.kind = T_ARROW;
                } else {
                    token.kind = T_MINUS;
                }
                break;
            case '*': token.kind = T_STAR; break;
            case '/': token.kind = T_SLASH; break;
            case '%': token.kind = T_PERCENT; break;
            case '(': token.kind = T_LPAREN; break;
            case ')': token.kind = T_RPAREN; break;
            case '{': token.kind = T_LBRACE; break;
            case '}': token.kind = T_RBRACE; break;
            case '[': token.kind = T_LBRACKET; break;
            case ']': token.kind = T_RBRACKET; break;
            case ',': token.kind = T_COMMA; break;
            case ';': token.kind = T_SEMI; break;
            case ':': token.kind = T_COLON; break;
            case '.': token.kind = T_DOT; break;
            case '=':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '=') {
                    lexer.position += 1;
                    token.kind = T_EQ;
                } else {
                    token.kind = T_ASSIGN;
                }
                break;
            case '!':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '=') {
                    lexer.position += 1;
                    token.kind = T_NE;
                } else {
                    token.kind = T_BANG;
                }
                break;
            case '<':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '=') {
                    lexer.position += 1;
                    token.kind = T_LE;
                } else {
                    token.kind = T_LT;
                }
                break;
            case '>':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '=') {
                    lexer.position += 1;
                    token.kind = T_GE;
                } else {
                    token.kind = T_GT;
                }
                break;
            case '&':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '&') {
                    lexer.position += 1;
                    token.kind = T_AND;
                } else {
                    die("line %d: expected &&", token.line);
                }
                break;
            case '|':
                if (lexer.position < lexer.length &&
                    lexer.source[lexer.position] == '|') {
                    lexer.position += 1;
                    token.kind = T_OR;
                } else {
                    die("line %d: expected ||", token.line);
                }
                break;
            default:
                die("line %d: unexpected character '%c'", token.line, character);
            }
        }
        token_push(&list, token);
    }

    Token eof;
    eof.kind = T_EOF;
    eof.ival = 0;
    eof.text = NULL;
    eof.line = lexer.line;
    token_push(&list, eof);
    *token_count = list.count;
    return list.items;
}

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef enum {
    E_INT, E_STR, E_BOOL, E_VAR, E_ENUM, E_INDEX, E_FIELD, E_BIN, E_UN, E_CALL,
    E_INIT
} ExprKind;
enum {
    TY_INT = 1, TY_TEKS = 2, TY_ARRAY = 3, TY_BOOL = 4, TY_PTR = 5,
    TY_DAFTAR = 6, TY_STRUCT = 100, TY_ENUM = 200
};
typedef int Type;

#define MAX_STRUCTS 64
#define MAX_FIELDS 32
#define MAX_ENUMS 64
#define MAX_VARIANTS 32

typedef struct {
    char *name;
    int field_count;
    char *field_names[MAX_FIELDS];
    Type field_types[MAX_FIELDS];
} StructDef;

typedef struct {
    char *name;
    int variant_count;
    char *variant_names[MAX_VARIANTS];
} EnumDef;

static char *include_names[64];
static int include_count = 0;
static StructDef struct_table[MAX_STRUCTS];
static int struct_table_count = 0;
static EnumDef enum_table[MAX_ENUMS];
static int enum_table_count = 0;

static int is_struct_type(Type type) {
    return type >= TY_STRUCT && type < TY_ENUM;
}

struct Expr {
    ExprKind kind;
    Type type;
    int64_t ival;
    char *text;
    int op;
    Expr *a;
    Expr *b;
    Expr **args;
    int argc;
    int is_extern;
};

typedef enum {
    S_STATE, S_ASSIGN, S_INDEX_ASSIGN, S_FIELD_ASSIGN, S_IF, S_WHILE,
    S_RETURN, S_EXPR
} StmtKind;

struct Stmt {
    StmtKind kind;
    char *name;
    Type var_type;
    int is_array;
    int64_t array_size;
    Expr *expr;
    Expr *index;
    Expr *target;
    Stmt **body;
    int body_count;
    Stmt **else_body;
    int else_count;
    int is_global;
    int line;
};

typedef struct {
    Stmt **items;
    int count;
    int cap;
} StmtList;

typedef struct {
    Expr **items;
    int count;
    int cap;
} ExprList;

typedef struct {
    char *name;
    char *params[16];
    Type param_types[16];
    Type ret_type;
    int param_count;
    int is_extern;
    Stmt **body;
    int body_count;
} Func;

typedef struct {
    Func *items;
    int count;
    int cap;
} FuncList;

typedef struct {
    Token *tokens;
    int count;
    int position;
    int expr_depth;
    int init_depth;
    FuncList funcs;
} Parser;

static void *xcalloc(size_t count, size_t size) {
    void *memory = calloc(count, size);
    if (memory == NULL) {
        die("out of memory");
    }
    return memory;
}

static void stmt_list_push(StmtList *list, Stmt *statement) {
    if (list->count == list->cap) {
        int capacity = list->cap == 0 ? 8 : list->cap * 2;
        Stmt **grown = realloc(list->items, (size_t)capacity * sizeof(Stmt *));
        if (grown == NULL) {
            die("out of memory");
        }
        list->items = grown;
        list->cap = capacity;
    }
    list->items[list->count] = statement;
    list->count += 1;
}

static void expr_list_push(ExprList *list, Expr *expression) {
    if (list->count == list->cap) {
        int capacity = list->cap == 0 ? 4 : list->cap * 2;
        Expr **grown = realloc(list->items, (size_t)capacity * sizeof(Expr *));
        if (grown == NULL) {
            die("out of memory");
        }
        list->items = grown;
        list->cap = capacity;
    }
    list->items[list->count] = expression;
    list->count += 1;
}

static void func_list_push(FuncList *list, Func function) {
    if (list->count == list->cap) {
        int capacity = list->cap == 0 ? 8 : list->cap * 2;
        Func *grown = realloc(list->items, (size_t)capacity * sizeof(Func));
        if (grown == NULL) {
            die("out of memory");
        }
        list->items = grown;
        list->cap = capacity;
    }
    list->items[list->count] = function;
    list->count += 1;
}

static Token *peek(Parser *parser) {
    return &parser->tokens[parser->position];
}

static Token *advance(Parser *parser) {
    Token *token = &parser->tokens[parser->position];
    if (token->kind != T_EOF) {
        parser->position += 1;
    }
    return token;
}

static int check(Parser *parser, TokenKind kind) {
    return peek(parser)->kind == kind;
}

static int match(Parser *parser, TokenKind kind) {
    if (check(parser, kind)) {
        advance(parser);
        return 1;
    }
    return 0;
}

static Token *expect(Parser *parser, TokenKind kind, const char *what) {
    if (!check(parser, kind)) {
        die("line %d: expected %s", peek(parser)->line, what);
    }
    return advance(parser);
}

static Expr *new_expr(ExprKind kind) {
    Expr *expression = xcalloc(1, sizeof(Expr));
    expression->kind = kind;
    return expression;
}

static Stmt *new_stmt(StmtKind kind) {
    Stmt *statement = xcalloc(1, sizeof(Stmt));
    statement->kind = kind;
    return statement;
}

static Expr *make_binary(int op, Expr *left, Expr *right) {
    Expr *expression = new_expr(E_BIN);
    expression->op = op;
    expression->a = left;
    expression->b = right;
    return expression;
}

static Expr *parse_expr(Parser *parser);

static Expr *parse_initializer(Parser *parser) {
    if (parser->init_depth >= 256) {
        die("line %d: initializer too deeply nested", peek(parser)->line);
    }
    if (match(parser, T_LBRACE)) {
        parser->init_depth++;
        ExprList items;
        items.items = NULL;
        items.count = 0;
        items.cap = 0;
        if (!check(parser, T_RBRACE)) {
            while (1) {
                expr_list_push(&items, parse_initializer(parser));
                if (!match(parser, T_COMMA)) {
                    break;
                }
                if (check(parser, T_RBRACE)) {
                    break;
                }
            }
        }
        expect(parser, T_RBRACE, "}");
        parser->init_depth--;
        Expr *expression = new_expr(E_INIT);
        expression->args = items.items;
        expression->argc = items.count;
        return expression;
    }
    return parse_expr(parser);
}

static Expr *parse_primary(Parser *parser) {
    Token *token = peek(parser);
    if (token->kind == T_INT) {
        if (token->is_min_literal) {
            die("line %d: integer literal is out of range", token->line);
        }
        advance(parser);
        Expr *expression = new_expr(E_INT);
        expression->ival = token->ival;
        return expression;
    }
    if (token->kind == T_STR) {
        advance(parser);
        Expr *expression = new_expr(E_STR);
        expression->text = token->text;
        return expression;
    }
    if (token->kind == T_KW_BENAR || token->kind == T_KW_SALAH) {
        advance(parser);
        Expr *expression = new_expr(E_BOOL);
        expression->ival = token->kind == T_KW_BENAR ? 1 : 0;
        return expression;
    }
    if (token->kind == T_IDENT) {
        advance(parser);
        char *name = token->text;
        if (match(parser, T_LPAREN)) {
            ExprList arguments;
            arguments.items = NULL;
            arguments.count = 0;
            arguments.cap = 0;
            if (!check(parser, T_RPAREN)) {
                do {
                    expr_list_push(&arguments, parse_expr(parser));
                } while (match(parser, T_COMMA));
            }
            expect(parser, T_RPAREN, ")");
            Expr *expression = new_expr(E_CALL);
            expression->text = name;
            expression->args = arguments.items;
            expression->argc = arguments.count;
            return expression;
        }
        Expr *expression = new_expr(E_VAR);
        expression->text = name;
        return expression;
    }
    if (match(parser, T_LPAREN)) {
        Expr *expression = parse_expr(parser);
        expect(parser, T_RPAREN, ")");
        return expression;
    }
    die("line %d: expected an expression", token->line);
    return NULL;
}

static Expr *parse_postfix(Parser *parser) {
    Expr *expression = parse_primary(parser);
    while (1) {
        if (match(parser, T_LBRACKET)) {
            Expr *index = parse_expr(parser);
            expect(parser, T_RBRACKET, "]");
            if (expression->kind != E_VAR) {
                die("line %d: only a variable can be indexed",
                    peek(parser)->line);
            }
            Expr *indexed = new_expr(E_INDEX);
            indexed->text = expression->text;
            indexed->a = index;
            free(expression);
            expression = indexed;
        } else if (match(parser, T_DOT)) {
            Token *field = expect(parser, T_IDENT, "field name");
            Expr *access = new_expr(E_FIELD);
            access->a = expression;
            access->text = field->text;
            expression = access;
        } else {
            break;
        }
    }
    return expression;
}

static Expr *parse_unary(Parser *parser) {
    if (check(parser, T_MINUS) || check(parser, T_BANG)) {
        int op = advance(parser)->kind;
        if (op == T_MINUS && check(parser, T_INT) &&
            peek(parser)->is_min_literal) {
            Token *token = advance(parser);
            Expr *expression = new_expr(E_INT);
            expression->ival = INT64_MIN;
            (void)token;
            return expression;
        }
        Expr *expression = new_expr(E_UN);
        expression->op = op;
        expression->a = parse_unary(parser);
        return expression;
    }
    return parse_postfix(parser);
}

static Expr *parse_multiplicative(Parser *parser) {
    Expr *expression = parse_unary(parser);
    while (check(parser, T_STAR) || check(parser, T_SLASH) ||
           check(parser, T_PERCENT)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_unary(parser));
    }
    return expression;
}

static Expr *parse_additive(Parser *parser) {
    Expr *expression = parse_multiplicative(parser);
    while (check(parser, T_PLUS) || check(parser, T_MINUS)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_multiplicative(parser));
    }
    return expression;
}

static Expr *parse_relational(Parser *parser) {
    Expr *expression = parse_additive(parser);
    while (check(parser, T_LT) || check(parser, T_GT) ||
           check(parser, T_LE) || check(parser, T_GE)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_additive(parser));
    }
    return expression;
}

static Expr *parse_equality(Parser *parser) {
    Expr *expression = parse_relational(parser);
    while (check(parser, T_EQ) || check(parser, T_NE)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_relational(parser));
    }
    return expression;
}

static Expr *parse_and(Parser *parser) {
    Expr *expression = parse_equality(parser);
    while (check(parser, T_AND)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_equality(parser));
    }
    return expression;
}

static Expr *parse_or(Parser *parser) {
    Expr *expression = parse_and(parser);
    while (check(parser, T_OR)) {
        int op = advance(parser)->kind;
        expression = make_binary(op, expression, parse_and(parser));
    }
    return expression;
}

static Expr *parse_expr(Parser *parser) {
    if (parser->expr_depth >= 256) {
        die("line %d: expression too deeply nested", peek(parser)->line);
    }
    parser->expr_depth++;
    Expr *expression = parse_or(parser);
    parser->expr_depth--;
    return expression;
}

static Stmt *parse_stmt(Parser *parser);
static void parse_block(Parser *parser, StmtList *out);
static int is_internal_name(const char *name);

static Stmt *parse_if_after_jika(Parser *parser, int line) {
    expect(parser, T_LPAREN, "(");
    Expr *condition = parse_expr(parser);
    expect(parser, T_RPAREN, ")");
    StmtList body;
    body.items = NULL;
    body.count = 0;
    body.cap = 0;
    parse_block(parser, &body);
    Stmt *statement = new_stmt(S_IF);
    statement->line = line;
    statement->expr = condition;
    statement->body = body.items;
    statement->body_count = body.count;
    if (match(parser, T_KW_SELAIN)) {
        if (check(parser, T_KW_JIKA)) {
            int inner_line = peek(parser)->line;
            match(parser, T_KW_JIKA);
            Stmt *inner = parse_if_after_jika(parser, inner_line);
            statement->else_body = xcalloc(1, sizeof(Stmt *));
            statement->else_body[0] = inner;
            statement->else_count = 1;
        } else {
            StmtList alternative;
            alternative.items = NULL;
            alternative.count = 0;
            alternative.cap = 0;
            parse_block(parser, &alternative);
            statement->else_body = alternative.items;
            statement->else_count = alternative.count;
        }
    }
    return statement;
}

static StructDef *struct_lookup(const char *name) {
    for (int i = 0; i < struct_table_count; i++) {
        if (strcmp(struct_table[i].name, name) == 0) {
            return &struct_table[i];
        }
    }
    return NULL;
}

static StructDef *struct_by_type(Type type) {
    if (type < TY_STRUCT) {
        return NULL;
    }
    int index = type - TY_STRUCT;
    if (index < 0 || index >= struct_table_count) {
        return NULL;
    }
    return &struct_table[index];
}

static int struct_field_index(StructDef *definition, const char *name) {
    for (int i = 0; i < definition->field_count; i++) {
        if (strcmp(definition->field_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

static EnumDef *enum_lookup(const char *name) {
    for (int i = 0; i < enum_table_count; i++) {
        if (strcmp(enum_table[i].name, name) == 0) {
            return &enum_table[i];
        }
    }
    return NULL;
}

static int enum_variant_index(EnumDef *definition, const char *name) {
    for (int i = 0; i < definition->variant_count; i++) {
        if (strcmp(definition->variant_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

static int variant_lookup(const char *name, Type *type, int64_t *value) {
    for (int i = 0; i < enum_table_count; i++) {
        int index = enum_variant_index(&enum_table[i], name);
        if (index >= 0) {
            *type = TY_ENUM + i;
            *value = index;
            return 1;
        }
    }
    return 0;
}

static Type parse_type(Parser *parser, const char *context) {
    if (match(parser, T_KW_INT)) {
        return TY_INT;
    }
    if (match(parser, T_KW_PTR)) {
        return TY_PTR;
    }
    if (match(parser, T_KW_TEKS)) {
        return TY_TEKS;
    }
    if (match(parser, T_KW_BOOL)) {
        return TY_BOOL;
    }
    if (check(parser, T_IDENT) && strcmp(peek(parser)->text, "daftar_int") == 0) {
        advance(parser);
        return TY_DAFTAR;
    }
    if (check(parser, T_IDENT)) {
        StructDef *structure = struct_lookup(peek(parser)->text);
        if (structure != NULL) {
            advance(parser);
            return TY_STRUCT + (int)(structure - struct_table);
        }
        EnumDef *enumeration = enum_lookup(peek(parser)->text);
        if (enumeration != NULL) {
            advance(parser);
            return TY_ENUM + (int)(enumeration - enum_table);
        }
        die("line %d: unknown type '%s' for %s", peek(parser)->line,
            peek(parser)->text, context);
    }
    die("line %d: expected a type for %s", peek(parser)->line, context);
    return TY_INT;
}

static void parse_struct_decl(Parser *parser) {
    Token *name = expect(parser, T_IDENT, "struct name");
    if (struct_lookup(name->text) != NULL || enum_lookup(name->text) != NULL) {
        die("line %d: type '%s' already declared", name->line, name->text);
    }
    if (struct_table_count >= MAX_STRUCTS) {
        die("line %d: too many struct types", name->line);
    }
    StructDef *definition = &struct_table[struct_table_count];
    definition->name = name->text;
    definition->field_count = 0;
    expect(parser, T_LBRACE, "{");
    while (!check(parser, T_RBRACE) && !check(parser, T_EOF)) {
        Token *field = expect(parser, T_IDENT, "field name");
        if (struct_field_index(definition, field->text) >= 0) {
            die("line %d: field '%s' already declared", field->line,
                field->text);
        }
        expect(parser, T_COLON, ":");
        Type field_type = parse_type(parser, "struct field");
        if (definition->field_count >= MAX_FIELDS) {
            die("line %d: too many fields in struct", field->line);
        }
        definition->field_names[definition->field_count] = field->text;
        definition->field_types[definition->field_count] = field_type;
        definition->field_count += 1;
        expect(parser, T_SEMI, ";");
    }
    if (definition->field_count == 0) {
        die("line %d: struct must have at least one field", name->line);
    }
    expect(parser, T_RBRACE, "}");
    match(parser, T_SEMI);
    struct_table_count += 1;
}

static void parse_enum_decl(Parser *parser) {
    Token *name = expect(parser, T_IDENT, "enum name");
    if (struct_lookup(name->text) != NULL || enum_lookup(name->text) != NULL) {
        die("line %d: type '%s' already declared", name->line, name->text);
    }
    if (enum_table_count >= MAX_ENUMS) {
        die("line %d: too many enum types", name->line);
    }
    EnumDef *definition = &enum_table[enum_table_count];
    definition->name = name->text;
    definition->variant_count = 0;
    expect(parser, T_LBRACE, "{");
    while (!check(parser, T_RBRACE) && !check(parser, T_EOF)) {
        Token *variant = expect(parser, T_IDENT, "enum variant");
        Type existing_type;
        int64_t existing_value;
        if (enum_variant_index(definition, variant->text) >= 0) {
            die("line %d: variant '%s' already declared", variant->line,
                variant->text);
        }
        if (variant_lookup(variant->text, &existing_type, &existing_value)) {
            die("line %d: variant '%s' already declared", variant->line,
                variant->text);
        }
        if (definition->variant_count >= MAX_VARIANTS) {
            die("line %d: too many variants in enum", variant->line);
        }
        definition->variant_names[definition->variant_count] = variant->text;
        definition->variant_count += 1;
        if (match(parser, T_COMMA)) {
            if (check(parser, T_RBRACE)) {
                break;
            }
        } else {
            break;
        }
    }
    if (definition->variant_count == 0) {
        die("line %d: enum must have at least one variant", name->line);
    }
    expect(parser, T_RBRACE, "}");
    match(parser, T_SEMI);
    enum_table_count += 1;
}

static Stmt *parse_stmt(Parser *parser) {
    int stmt_line = peek(parser)->line;
    if (match(parser, T_KW_STATE)) {
        Token *name = expect(parser, T_IDENT, "variable name");
        if (is_internal_name(name->text)) {
            die("line %d: name '%s' is reserved", name->line, name->text);
        }
        expect(parser, T_COLON, ":");
        Type var_type = parse_type(parser, "state declaration");
        int is_array = 0;
        int64_t array_size = 0;
        if (match(parser, T_LBRACKET)) {
            Token *size = expect(parser, T_INT, "array size");
            array_size = size->ival;
            expect(parser, T_RBRACKET, "]");
            is_array = 1;
            if (array_size <= 0) {
                die("line %d: array size must be positive", size->line);
            }
            if (var_type != TY_INT && !is_struct_type(var_type)) {
                die("line %d: arrays must hold int or struct elements",
                    size->line);
            }
        }
        Expr *initializer = NULL;
        if (match(parser, T_ASSIGN)) {
            initializer = parse_initializer(parser);
        }
        expect(parser, T_SEMI, ";");
        Stmt *statement = new_stmt(S_STATE);
        statement->line = stmt_line;
        statement->name = name->text;
        statement->var_type = var_type;
        statement->is_array = is_array;
        statement->array_size = array_size;
        statement->expr = initializer;
        return statement;
    }
    if (match(parser, T_KW_JIKA)) {
        return parse_if_after_jika(parser, stmt_line);
    }
    if (match(parser, T_KW_SELAMA)) {
        expect(parser, T_LPAREN, "(");
        Expr *condition = parse_expr(parser);
        expect(parser, T_RPAREN, ")");
        StmtList body;
        body.items = NULL;
        body.count = 0;
        body.cap = 0;
        parse_block(parser, &body);
        Stmt *statement = new_stmt(S_WHILE);
        statement->line = stmt_line;
        statement->expr = condition;
        statement->body = body.items;
        statement->body_count = body.count;
        return statement;
    }
    if (match(parser, T_KW_KEMBALI)) {
        Expr *value = parse_expr(parser);
        expect(parser, T_SEMI, ";");
        Stmt *statement = new_stmt(S_RETURN);
        statement->line = stmt_line;
        statement->expr = value;
        return statement;
    }

    Expr *expression = parse_expr(parser);
    if (match(parser, T_ASSIGN)) {
        Expr *value = parse_expr(parser);
        expect(parser, T_SEMI, ";");
        if (expression->kind == E_VAR) {
            Stmt *statement = new_stmt(S_ASSIGN);
            statement->line = stmt_line;
            statement->name = expression->text;
            statement->expr = value;
            free(expression);
            return statement;
        }
        if (expression->kind == E_INDEX) {
            Stmt *statement = new_stmt(S_INDEX_ASSIGN);
            statement->line = stmt_line;
            statement->name = expression->text;
            statement->index = expression->a;
            statement->expr = value;
            free(expression);
            return statement;
        }
        if (expression->kind == E_FIELD) {
            Stmt *statement = new_stmt(S_FIELD_ASSIGN);
            statement->line = stmt_line;
            statement->target = expression;
            statement->expr = value;
            return statement;
        }
        die("line %d: invalid assignment target", peek(parser)->line);
    }
    expect(parser, T_SEMI, ";");
    Stmt *statement = new_stmt(S_EXPR);
    statement->line = stmt_line;
    statement->expr = expression;
    return statement;
}

static void parse_block(Parser *parser, StmtList *out) {
    expect(parser, T_LBRACE, "{");
    while (!check(parser, T_RBRACE) && !check(parser, T_EOF)) {
        stmt_list_push(out, parse_stmt(parser));
    }
    expect(parser, T_RBRACE, "}");
}

static int is_reserved(const char *name) {
    static const char *names[] = {
        "cetak", "cetak_teks", "tulis_teks", "tulis_galat", "tulis_galat_int",
        "tulis_byte",
        "tulis_arr", "panjang", "byte_teks", "teks_eq", "baca_file", "arg",
        "argc", "keluar", "alokasi_teks", "teks_salin", "teks_gabung",
        "bebas_teks", "teks_dari_arr", "alok", "bebas", "ptr_set", "ptr_byte",
        "daftar_baru", "daftar_dorong", "daftar_ambil", "daftar_ubah",
        "daftar_panjang", "daftar_bebas"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcmp(name, names[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int is_internal_name(const char *name) {
    static const char *reserved[] = {
        "auto", "break", "case", "char", "const", "continue", "default",
        "do", "double", "else", "enum", "extern", "float", "for", "goto",
        "if", "inline", "int", "long", "register", "restrict", "return",
        "short", "signed", "sizeof", "static", "struct", "switch", "typedef",
        "union", "unsigned", "void", "volatile", "while", "_Bool",
        "_Complex", "_Imaginary", "main", "printf", "fprintf", "fopen",
        "fclose", "fgetc", "fputc", "fputs", "strlen", "exit", "malloc",
        "free", "NULL"
    };
    if (strncmp(name, "alir_", 5) == 0) {
        return 1;
    }
    for (size_t i = 0; i < sizeof(reserved) / sizeof(reserved[0]); i++) {
        if (strcmp(name, reserved[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static void parse_function_ex(Parser *parser, int is_extern) {
    Token *name = expect(parser, T_IDENT, "function name");
    if (is_reserved(name->text) || is_internal_name(name->text)) {
        die("line %d: function name '%s' is reserved", name->line, name->text);
    }
    for (int i = 0; i < parser->funcs.count; i++) {
        if (strcmp(parser->funcs.items[i].name, name->text) == 0) {
            die("line %d: nama ganda: function '%s' already declared", name->line, name->text);
        }
    }
    expect(parser, T_LPAREN, "(");
    Func function;
    function.name = name->text;
    function.param_count = 0;
    function.ret_type = TY_INT;
    function.is_extern = is_extern;
    function.body = NULL;
    function.body_count = 0;
    if (!check(parser, T_RPAREN)) {
        do {
            Token *parameter = expect(parser, T_IDENT, "parameter name");
            if (is_internal_name(parameter->text)) {
                die("line %d: parameter name '%s' is reserved", parameter->line,
                    parameter->text);
            }
            Type parameter_type = TY_INT;
            if (match(parser, T_COLON)) {
                parameter_type = parse_type(parser, "parameter");
            }
            if (function.param_count == 16) {
                die("line %d: too many parameters", parameter->line);
            }
            function.params[function.param_count] = parameter->text;
            function.param_types[function.param_count] = parameter_type;
            function.param_count += 1;
        } while (match(parser, T_COMMA));
    }
    expect(parser, T_RPAREN, ")");
    if (match(parser, T_ARROW)) {
        function.ret_type = parse_type(parser, "return type");
    }
    if (is_extern) {
        expect(parser, T_SEMI, ";");
        func_list_push(&parser->funcs, function);
        return;
    }
    StmtList body;
    body.items = NULL;
    body.count = 0;
    body.cap = 0;
    parse_block(parser, &body);
    function.body = body.items;
    function.body_count = body.count;
    func_list_push(&parser->funcs, function);
}

static void parse_function(Parser *parser) {
    parse_function_ex(parser, 0);
}

static void parse_program(Parser *parser, StmtList *main_body) {
    while (!check(parser, T_EOF)) {
        if (match(parser, T_KW_SERTAKAN)) {
            Token *header = expect(parser, T_STR, "header name string");
            expect(parser, T_SEMI, ";");
            if (include_count >= 64) {
                die("line %d: too many include headers", header->line);
            }
            if (header->text[0] == '\0' || strchr(header->text, '>') != NULL) {
                die("line %d: invalid include header for sertakan", header->line);
            }
            for (const unsigned char *p = (const unsigned char *)header->text;
                 *p != '\0'; p++) {
                if (*p <= 32 || *p > 126) {
                    die("line %d: invalid include header for sertakan", header->line);
                }
            }
            include_names[include_count++] = header->text;
        } else if (match(parser, T_KW_EKSTERN)) {
            expect(parser, T_KW_FUNGSI, "fungsi");
            parse_function_ex(parser, 1);
        } else if (match(parser, T_KW_FUNGSI)) {
            parse_function(parser);
        } else if (match(parser, T_KW_STRUKTUR)) {
            parse_struct_decl(parser);
        } else if (match(parser, T_KW_ENUM)) {
            parse_enum_decl(parser);
        } else {
            stmt_list_push(main_body, parse_stmt(parser));
        }
    }
}

typedef struct {
    char *name;
    Type type;
    int is_array;
    int depth;
} Binding;

typedef struct {
    Binding vars[2048];
    int var_count;
    int depth;
    Func *funcs;
    int func_count;
    Func *current;
} Checker;

static const char *type_name(Type type) {
    if (type == TY_TEKS) {
        return "teks";
    }
    if (type == TY_BOOL) {
        return "bool";
    }
    if (type == TY_PTR) {
        return "ptr";
    }
    if (type == TY_DAFTAR) {
        return "daftar_int";
    }
    if (is_struct_type(type)) {
        return "struct";
    }
    if (type >= TY_ENUM) {
        return "enum";
    }
    return "int";
}

static Binding *checker_lookup(Checker *checker, const char *name) {
    for (int i = checker->var_count - 1; i >= 0; i--) {
        if (strcmp(checker->vars[i].name, name) == 0) {
            return &checker->vars[i];
        }
    }
    return NULL;
}

static Func *checker_function(Checker *checker, const char *name);

static void checker_bind(Checker *checker, char *name, Type type,
                         int is_array) {
    if (checker->depth == 0 && checker_function(checker, name) != NULL) {
        die("nama ganda: '%s' is already declared as a function", name);
    }
    for (int i = checker->var_count - 1; i >= 0; i--) {
        if (checker->vars[i].depth < checker->depth) {
            break;
        }
        if (strcmp(checker->vars[i].name, name) == 0) {
            die("'%s' is already declared in this scope", name);
        }
    }
    if (checker->var_count >= 2048) {
        die("too many variables");
    }
    checker->vars[checker->var_count].name = name;
    checker->vars[checker->var_count].type = type;
    checker->vars[checker->var_count].is_array = is_array;
    checker->vars[checker->var_count].depth = checker->depth;
    checker->var_count += 1;
}

static void checker_enter(Checker *checker) {
    if (checker->depth >= 128) {
        die("block nesting too deep");
    }
    checker->depth += 1;
}

static void checker_leave(Checker *checker) {
    while (checker->var_count > 0 &&
           checker->vars[checker->var_count - 1].depth == checker->depth) {
        checker->var_count -= 1;
    }
    checker->depth -= 1;
}

static Func *checker_function(Checker *checker, const char *name) {
    for (int i = 0; i < checker->func_count; i++) {
        if (strcmp(checker->funcs[i].name, name) == 0) {
            return &checker->funcs[i];
        }
    }
    return NULL;
}

static void checker_expect(Type actual, Type expected, const char *what) {
    if (actual != expected) {
        die("%s: expected %s, got %s", what, type_name(expected),
            type_name(actual));
    }
}

static void checker_arity(Expr *call, int expected, const char *name) {
    if (call->argc != expected) {
        die("%s expects %d argument(s), got %d", name, expected, call->argc);
    }
}

static void checker_array_arg(Checker *checker, Expr *argument,
                              const char *builtin) {
    Binding *binding;
    if (argument->kind != E_VAR) {
        die("%s needs an array variable", builtin);
    }
    binding = checker_lookup(checker, argument->text);
    if (binding == NULL || !binding->is_array) {
        die("%s: '%s' is not an array", builtin, argument->text);
    }
    if (binding->type != TY_INT) {
        die("%s: '%s' is not an int array", builtin, argument->text);
    }
}

static Type check_expr(Checker *checker, Expr *expression);

static void checker_condition(Checker *checker, Expr *expression,
                              const char *what) {
    Type actual = check_expr(checker, expression);
    if (actual != TY_INT && actual != TY_BOOL) {
        die("%s: expected int or bool, got %s", what, type_name(actual));
    }
}


static int check_builtin(Checker *checker, Expr *call, Type *result) {
    const char *name = call->text;
    if (strcmp(name, "argc") == 0) {
        checker_arity(call, 0, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "arg") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_INT, name);
        *result = TY_TEKS;
        return 1;
    }
    if (strcmp(name, "cetak") == 0 || strcmp(name, "tulis_byte") == 0 ||
        strcmp(name, "tulis_galat_int") == 0 ||
        strcmp(name, "keluar") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "cetak_teks") == 0 || strcmp(name, "tulis_teks") == 0 ||
        strcmp(name, "tulis_galat") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "panjang") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "byte_teks") == 0) {
        checker_arity(call, 2, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "teks_eq") == 0) {
        checker_arity(call, 2, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        checker_expect(check_expr(checker, call->args[1]), TY_TEKS, name);
        *result = TY_BOOL;
        return 1;
    }
    if (strcmp(name, "tulis_arr") == 0) {
        checker_arity(call, 3, name);
        checker_array_arg(checker, call->args[0], name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        checker_expect(check_expr(checker, call->args[2]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "baca_file") == 0) {
        checker_arity(call, 3, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        checker_array_arg(checker, call->args[1], name);
        checker_expect(check_expr(checker, call->args[2]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "alokasi_teks") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_INT, name);
        *result = TY_TEKS;
        return 1;
    }
    if (strcmp(name, "teks_salin") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        *result = TY_TEKS;
        return 1;
    }
    if (strcmp(name, "teks_gabung") == 0) {
        checker_arity(call, 2, name);
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        checker_expect(check_expr(checker, call->args[1]), TY_TEKS, name);
        *result = TY_TEKS;
        return 1;
    }
    if (strcmp(name, "bebas_teks") == 0) {
        checker_arity(call, 1, name);
        if (call->args[0]->kind != E_VAR) {
            die("bebas_teks needs a text variable");
        }
        checker_expect(check_expr(checker, call->args[0]), TY_TEKS, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "teks_dari_arr") == 0) {
        checker_arity(call, 3, name);
        checker_array_arg(checker, call->args[0], name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        checker_expect(check_expr(checker, call->args[2]), TY_INT, name);
        *result = TY_TEKS;
        return 1;
    }
    if (strcmp(name, "alok") == 0) {
        checker_arity(call, 1, name);
        checker_expect(check_expr(checker, call->args[0]), TY_INT, name);
        *result = TY_PTR;
        return 1;
    }
    if (strcmp(name, "bebas") == 0) {
        checker_arity(call, 1, name);
        if (call->args[0]->kind != E_VAR) {
            die("bebas needs a pointer variable");
        }
        checker_expect(check_expr(checker, call->args[0]), TY_PTR, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "ptr_set") == 0) {
        checker_arity(call, 3, name);
        checker_expect(check_expr(checker, call->args[0]), TY_PTR, name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        checker_expect(check_expr(checker, call->args[2]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "daftar_baru") == 0) {
        checker_arity(call, 0, name);
        *result = TY_DAFTAR;
        return 1;
    }
    if (strcmp(name, "daftar_ubah") == 0) {
        checker_arity(call, 3, name);
        checker_expect(check_expr(checker, call->args[0]), TY_DAFTAR, name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        checker_expect(check_expr(checker, call->args[2]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "daftar_panjang") == 0 || strcmp(name, "daftar_ambil") == 0 || strcmp(name, "daftar_dorong") == 0) {
        checker_arity(call, strcmp(name, "daftar_panjang") == 0 ? 1 : 2, name);
        checker_expect(check_expr(checker, call->args[0]), TY_DAFTAR, name);
        if (call->argc == 2) checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "daftar_bebas") == 0) {
        checker_arity(call, 1, name);
        if (call->args[0]->kind != E_VAR) die("daftar_bebas needs a daftar_int variable");
        checker_expect(check_expr(checker, call->args[0]), TY_DAFTAR, name);
        *result = TY_INT;
        return 1;
    }
    if (strcmp(name, "ptr_byte") == 0) {
        checker_arity(call, 2, name);
        checker_expect(check_expr(checker, call->args[0]), TY_PTR, name);
        checker_expect(check_expr(checker, call->args[1]), TY_INT, name);
        *result = TY_INT;
        return 1;
    }
    return 0;
}

static Type check_call(Checker *checker, Expr *call) {
    Func *function;
    Type result;
    if (check_builtin(checker, call, &result)) {
        return result;
    }
    function = checker_function(checker, call->text);
    if (function == NULL) {
        die("unknown function '%s'", call->text);
    }
    call->is_extern = function->is_extern;
    if (call->argc != function->param_count) {
        die("function '%s' expects %d argument(s), got %d", call->text,
            function->param_count, call->argc);
    }
    for (int i = 0; i < call->argc; i++) {
        checker_expect(check_expr(checker, call->args[i]),
                       function->param_types[i], call->text);
    }
    return function->ret_type;
}

static Type check_expr_impl(Checker *checker, Expr *expression) {
    Binding *binding;
    if (expression->kind == E_INIT) {
        die("initializer list is not allowed here");
    }
    if (expression->kind == E_INT) {
        return TY_INT;
    }
    if (expression->kind == E_STR) {
        return TY_TEKS;
    }
    if (expression->kind == E_BOOL) {
        return TY_BOOL;
    }
    if (expression->kind == E_VAR) {
        binding = checker_lookup(checker, expression->text);
        if (binding == NULL) {
            Type variant_type;
            int64_t variant_value;
            if (variant_lookup(expression->text, &variant_type,
                               &variant_value)) {
                expression->kind = E_ENUM;
                expression->ival = variant_value;
                return variant_type;
            }
            die("unknown variable '%s'", expression->text);
        }
        if (binding->is_array) {
            die("array '%s' cannot be used as a value", expression->text);
        }
        return binding->type;
    }
    if (expression->kind == E_INDEX) {
        binding = checker_lookup(checker, expression->text);
        if (binding == NULL || !binding->is_array) {
            die("'%s' is not an array", expression->text);
        }
        checker_expect(check_expr(checker, expression->a), TY_INT, "index");
        return binding->type;
    }
    if (expression->kind == E_FIELD) {
        Type base = check_expr(checker, expression->a);
        StructDef *definition = struct_by_type(base);
        int field;
        if (definition == NULL) {
            die("field '%s' needs a struct value", expression->text);
        }
        field = struct_field_index(definition, expression->text);
        if (field < 0) {
            die("struct has no field '%s'", expression->text);
        }
        return definition->field_types[field];
    }
    if (expression->kind == E_CALL) {
        return check_call(checker, expression);
    }
    if (expression->kind == E_UN) {
        if (expression->op == T_BANG) {
            checker_expect(check_expr(checker, expression->a), TY_BOOL,
                           "logical not");
            return TY_BOOL;
        }
        checker_expect(check_expr(checker, expression->a), TY_INT,
                       "unary operator");
        return TY_INT;
    }
    if (expression->op == T_LT || expression->op == T_GT ||
        expression->op == T_LE || expression->op == T_GE) {
        checker_expect(check_expr(checker, expression->a), TY_INT,
                       "comparison");
        checker_expect(check_expr(checker, expression->b), TY_INT,
                       "comparison");
        return TY_BOOL;
    }
    if (expression->op == T_EQ || expression->op == T_NE) {
        Type left = check_expr(checker, expression->a);
        Type right = check_expr(checker, expression->b);
        if (left != right) {
            die("equality needs matching operands");
        }
        if (left == TY_TEKS) {
            return TY_BOOL;
        }
        if (left != TY_INT && left != TY_BOOL && left != TY_PTR &&
            left != TY_DAFTAR && left < TY_ENUM) {
            die("equality needs int, bool, ptr, or enum operands");
        }
        return TY_BOOL;
    }
    if (expression->op == T_AND || expression->op == T_OR) {
        checker_expect(check_expr(checker, expression->a), TY_BOOL,
                       "logical operator");
        checker_expect(check_expr(checker, expression->b), TY_BOOL,
                       "logical operator");
        return TY_BOOL;
    }
    checker_expect(check_expr(checker, expression->a), TY_INT,
                   "binary operator");
    checker_expect(check_expr(checker, expression->b), TY_INT,
                   "binary operator");
    return TY_INT;
}

static Type check_expr(Checker *checker, Expr *expression) {
    Type type = check_expr_impl(checker, expression);
    expression->type = type;
    return type;
}

static int lvalue_expr(Checker *checker, Expr *expression) {
    if (expression->kind == E_VAR) {
        Binding *binding = checker_lookup(checker, expression->text);
        return binding != NULL && !binding->is_array;
    }
    if (expression->kind == E_FIELD) {
        return lvalue_expr(checker, expression->a);
    }
    if (expression->kind == E_INDEX) {
        Binding *binding = checker_lookup(checker, expression->text);
        return binding != NULL && binding->is_array &&
               is_struct_type(binding->type);
    }
    return 0;
}

static void check_initializer(Checker *checker, Expr *expression, Type type,
                              int is_array, int64_t size, const char *what) {
    if (is_array) {
        if (expression->kind != E_INIT) {
            die("array initializer must be a list");
        }
        if (expression->argc > size) {
            die("too many initializers for array");
        }
        for (int i = 0; i < expression->argc; i++) {
            check_initializer(checker, expression->args[i], type, 0, 0,
                              "array element");
        }
        return;
    }
    if (is_struct_type(type)) {
        StructDef *definition = struct_by_type(type);
        if (expression->kind == E_INIT) {
            if (definition == NULL) {
                die("unknown struct type");
            }
            if (expression->argc > definition->field_count) {
                die("too many initializers for struct");
            }
            for (int i = 0; i < expression->argc; i++) {
                check_initializer(checker, expression->args[i],
                                  definition->field_types[i], 0, 0,
                                  "struct field");
            }
        } else {
            checker_expect(check_expr(checker, expression), type, what);
        }
        return;
    }
    if (expression->kind == E_INIT) {
        die("scalar initializer cannot be a list");
    }
    checker_expect(check_expr(checker, expression), type, what);
}

static void check_stmt(Checker *checker, Stmt *statement) {
    Binding *binding;
    switch (statement->kind) {
    case S_STATE:
        if (!statement->is_global) {
            checker_bind(checker, statement->name, statement->var_type,
                         statement->is_array);
        }
        if (statement->expr != NULL) {
            check_initializer(checker, statement->expr, statement->var_type,
                              statement->is_array, statement->array_size,
                              "state initializer");
        }
        break;
    case S_ASSIGN:
        binding = checker_lookup(checker, statement->name);
        if (binding == NULL) {
            die("unknown variable '%s'", statement->name);
        }
        if (binding->is_array) {
            die("cannot assign to array '%s'", statement->name);
        }
        checker_expect(check_expr(checker, statement->expr), binding->type,
                       "assignment");
        break;
    case S_INDEX_ASSIGN:
        binding = checker_lookup(checker, statement->name);
        if (binding == NULL || !binding->is_array) {
            die("'%s' is not an array", statement->name);
        }
        checker_expect(check_expr(checker, statement->index), TY_INT, "index");
        checker_expect(check_expr(checker, statement->expr), binding->type,
                       "array element assignment");
        break;
    case S_FIELD_ASSIGN: {
        Type base;
        StructDef *definition;
        int field;
        base = check_expr(checker, statement->target->a);
        if (!lvalue_expr(checker, statement->target->a)) {
            die("field assignment needs a struct variable");
        }
        definition = struct_by_type(base);
        if (definition == NULL) {
            die("field '%s' needs a struct value", statement->target->text);
        }
        field = struct_field_index(definition, statement->target->text);
        if (field < 0) {
            die("struct has no field '%s'", statement->target->text);
        }
        checker_expect(check_expr(checker, statement->expr),
                       definition->field_types[field], "field assignment");
        break;
    }
    case S_IF:
        checker_condition(checker, statement->expr, "if condition");
        checker_enter(checker);
        for (int i = 0; i < statement->body_count; i++) {
            check_stmt(checker, statement->body[i]);
        }
        checker_leave(checker);
        if (statement->else_count > 0) {
            checker_enter(checker);
            for (int i = 0; i < statement->else_count; i++) {
                check_stmt(checker, statement->else_body[i]);
            }
            checker_leave(checker);
        }
        break;
    case S_WHILE:
        checker_condition(checker, statement->expr, "while condition");
        checker_enter(checker);
        for (int i = 0; i < statement->body_count; i++) {
            check_stmt(checker, statement->body[i]);
        }
        checker_leave(checker);
        break;
    case S_RETURN:
        if (checker->current == NULL) {
            checker_expect(check_expr(checker, statement->expr), TY_INT,
                           "return");
        } else {
            checker_expect(check_expr(checker, statement->expr),
                           checker->current->ret_type, "return");
        }
        break;
    case S_EXPR:
        check_expr(checker, statement->expr);
        break;
    }
}

static void check_program(Func *functions, int function_count,
                          Stmt *const *main_body, int main_count) {
    Checker checker;
    checker.var_count = 0;
    checker.depth = 0;
    checker.funcs = functions;
    checker.func_count = function_count;
    checker.current = NULL;
    for (int i = 0; i < main_count; i++) {
        if (main_body[i]->kind == S_STATE) {
            checker_bind(&checker, main_body[i]->name,
                         main_body[i]->var_type, main_body[i]->is_array);
        }
    }
    for (int i = 0; i < function_count; i++) {
        Func *function = &functions[i];
        checker.current = function;
        checker.depth = 1;
        for (int j = 0; j < function->param_count; j++) {
            checker_bind(&checker, function->params[j],
                         function->param_types[j], 0);
        }
        for (int j = 0; j < function->body_count; j++) {
            check_stmt(&checker, function->body[j]);
        }
        checker_leave(&checker);
        checker.current = NULL;
        checker.depth = 0;
    }
    for (int i = 0; i < main_count; i++) {
        check_stmt(&checker, main_body[i]);
    }
}


typedef struct {
    const char *name;
    int64_t size;
} ArrayDecl;

typedef struct {
    int uses_arg;
    int uses_baca_file;
    int uses_tulis_arr;
    int fast_mode;
    int seq_id;
    ArrayDecl arrays[256];
    int array_count;
} Codegen;

static void collect_arrays_stmt(Stmt *statement, Codegen *codegen) {
    if (statement == NULL) {
        return;
    }
    if (statement->kind == S_STATE && statement->is_array) {
        if (codegen->array_count >= 256) {
            die("too many arrays");
        }
        codegen->arrays[codegen->array_count].name = statement->name;
        codegen->arrays[codegen->array_count].size = statement->array_size;
        codegen->array_count += 1;
    }
    if (statement->kind == S_IF || statement->kind == S_WHILE) {
        for (int i = 0; i < statement->body_count; i++) {
            collect_arrays_stmt(statement->body[i], codegen);
        }
        for (int i = 0; i < statement->else_count; i++) {
            collect_arrays_stmt(statement->else_body[i], codegen);
        }
    }
}

static int array_unique_size(const Codegen *codegen, const char *name,
                             int64_t *size) {
    int found = 0;
    int64_t candidate = 0;
    for (int i = 0; i < codegen->array_count; i++) {
        if (strcmp(codegen->arrays[i].name, name) != 0) {
            continue;
        }
        if (!found) {
            found = 1;
            candidate = codegen->arrays[i].size;
        } else if (candidate != codegen->arrays[i].size) {
            return 0;
        }
    }
    if (!found) {
        return 0;
    }
    *size = candidate;
    return 1;
}

static int const_index_value(const Expr *expression, int64_t *value) {
    if (expression->kind == E_INT) {
        *value = expression->ival;
        return 1;
    }
    if (expression->kind == E_BOOL || expression->kind == E_ENUM) {
        *value = expression->ival;
        return 1;
    }
    if (expression->kind == E_UN && expression->op == T_MINUS) {
        int64_t inner;
        if (!const_index_value(expression->a, &inner)) {
            return 0;
        }
        if (inner == INT64_MIN) {
            return 0;
        }
        *value = -inner;
        return 1;
    }
    if (expression->kind == E_BIN) {
        int64_t left;
        int64_t right;
        int64_t result;
        if (!const_index_value(expression->a, &left) ||
            !const_index_value(expression->b, &right)) {
            return 0;
        }
        switch (expression->op) {
        case T_PLUS:
            if (__builtin_add_overflow(left, right, &result)) {
                return 0;
            }
            break;
        case T_MINUS:
            if (__builtin_sub_overflow(left, right, &result)) {
                return 0;
            }
            break;
        case T_STAR:
            if (__builtin_mul_overflow(left, right, &result)) {
                return 0;
            }
            break;
        case T_SLASH:
            if (right == 0 || (left == INT64_MIN && right == -1)) {
                return 0;
            }
            result = left / right;
            break;
        case T_PERCENT:
            if (right == 0 || (left == INT64_MIN && right == -1)) {
                return 0;
            }
            result = left % right;
            break;
        default:
            return 0;
        }
        *value = result;
        return 1;
    }
    return 0;
}

static void check_static_index(const Codegen *codegen, const char *name,
                               const Expr *index) {
    int64_t size;
    int64_t value;
    if (!array_unique_size(codegen, name, &size)) {
        return;
    }
    if (!const_index_value(index, &value)) {
        return;
    }
    if (value < 0 || value >= size) {
        die("constant index %lld is out of range for array '%s' (size %lld)",
            (long long)value, name, (long long)size);
    }
}

static int static_index_in_bounds(const Codegen *codegen, const char *name,
                                  const Expr *index, int64_t *value) {
    int64_t size;
    if (!array_unique_size(codegen, name, &size)) {
        return 0;
    }
    if (!const_index_value(index, value)) {
        return 0;
    }
    return *value >= 0 && *value < size;
}

#define RANGE_MAX 512
#define LOOP_MAX 64

static const char *range_name[RANGE_MAX];
static int64_t range_value[RANGE_MAX];
static int range_valid[RANGE_MAX];
static int range_count;

static const char *loop_name[LOOP_MAX];
static const char *loop_bound[LOOP_MAX];
static int64_t loop_start[LOOP_MAX];
static int64_t loop_limit[LOOP_MAX];
static int loop_le[LOOP_MAX];
static int loop_desc[LOOP_MAX];
static int loop_active[LOOP_MAX];
static int loop_step[LOOP_MAX];
static int loop_count;

#define IV_LIMIT 1000000000LL

static int range_get(const char *name, int64_t *value);

static int interval_add(int64_t alo, int64_t ahi, int64_t blo, int64_t bhi,
                        int64_t *lo, int64_t *hi) {
    int64_t l;
    int64_t h;
    if (__builtin_add_overflow(alo, blo, &l) ||
        __builtin_add_overflow(ahi, bhi, &h)) {
        return 0;
    }
    if (l < -IV_LIMIT || h > IV_LIMIT) {
        return 0;
    }
    *lo = l;
    *hi = h;
    return 1;
}

static int interval_sub(int64_t alo, int64_t ahi, int64_t blo, int64_t bhi,
                        int64_t *lo, int64_t *hi) {
    int64_t l;
    int64_t h;
    if (__builtin_sub_overflow(alo, bhi, &l) ||
        __builtin_sub_overflow(ahi, blo, &h)) {
        return 0;
    }
    if (l < -IV_LIMIT || h > IV_LIMIT) {
        return 0;
    }
    *lo = l;
    *hi = h;
    return 1;
}

static int interval_mul(int64_t alo, int64_t ahi, int64_t blo, int64_t bhi,
                        int64_t *lo, int64_t *hi) {
    int64_t p0;
    int64_t p1;
    int64_t p2;
    int64_t p3;
    int64_t mn;
    int64_t mx;
    if (__builtin_mul_overflow(alo, blo, &p0) ||
        __builtin_mul_overflow(alo, bhi, &p1) ||
        __builtin_mul_overflow(ahi, blo, &p2) ||
        __builtin_mul_overflow(ahi, bhi, &p3)) {
        return 0;
    }
    mn = p0;
    mx = p0;
    if (p1 < mn) mn = p1;
    if (p1 > mx) mx = p1;
    if (p2 < mn) mn = p2;
    if (p2 > mx) mx = p2;
    if (p3 < mn) mn = p3;
    if (p3 > mx) mx = p3;
    if (mn < -IV_LIMIT || mx > IV_LIMIT) {
        return 0;
    }
    *lo = mn;
    *hi = mx;
    return 1;
}

static int interval_div(int64_t alo, int64_t ahi, int64_t blo, int64_t bhi,
                        int64_t *lo, int64_t *hi) {
    int64_t l;
    int64_t h;
    if (blo != bhi || blo <= 0) {
        return 0;
    }
    l = alo / blo;
    h = ahi / bhi;
    if (l < -IV_LIMIT || h > IV_LIMIT) {
        return 0;
    }
    *lo = l;
    *hi = h;
    return 1;
}

static int interval_mod(int64_t alo, int64_t ahi, int64_t blo, int64_t bhi,
                        int64_t *lo, int64_t *hi) {
    int64_t c;
    if (blo != bhi || blo <= 0) {
        return 0;
    }
    c = blo;
    if (c == 1) {
        *lo = 0;
        *hi = 0;
    } else if (alo >= 0) {
        *lo = 0;
        *hi = c - 1;
    } else if (ahi <= 0) {
        *lo = -(c - 1);
        *hi = 0;
    } else {
        *lo = -(c - 1);
        *hi = c - 1;
    }
    return 1;
}

static int index_interval(const Expr *expression, int64_t *lo, int64_t *hi) {
    int64_t alo;
    int64_t ahi;
    int64_t blo;
    int64_t bhi;
    int64_t l;
    int64_t h;
    if (expression == NULL) {
        return 0;
    }
    switch (expression->kind) {
    case E_INT:
        if (expression->ival < -IV_LIMIT || expression->ival > IV_LIMIT) {
            return 0;
        }
        *lo = expression->ival;
        *hi = expression->ival;
        return 1;
    case E_VAR:
        for (int i = loop_count - 1; i >= 0; i--) {
            if (loop_active[i] &&
                strcmp(loop_name[i], expression->text) == 0) {
                if (loop_desc[i]) {
                    *lo = loop_le[i] ? loop_limit[i] : loop_limit[i] + 1;
                    *hi = loop_start[i];
                } else {
                    *lo = loop_start[i];
                    *hi = loop_le[i] ? loop_limit[i] : loop_limit[i] - 1;
                }
                if (*lo < -IV_LIMIT || *hi > IV_LIMIT) {
                    return 0;
                }
                return 1;
            }
        }
        if (range_get(expression->text, &l)) {
            if (l < -IV_LIMIT || l > IV_LIMIT) {
                return 0;
            }
            *lo = l;
            *hi = l;
            return 1;
        }
        return 0;
    case E_UN:
        if (expression->op != T_MINUS) {
            return 0;
        }
        if (!index_interval(expression->a, &alo, &ahi)) {
            return 0;
        }
        l = -ahi;
        h = -alo;
        if (l < -IV_LIMIT || h > IV_LIMIT) {
            return 0;
        }
        *lo = l;
        *hi = h;
        return 1;
    case E_BIN:
        if (!index_interval(expression->a, &alo, &ahi) ||
            !index_interval(expression->b, &blo, &bhi)) {
            return 0;
        }
        switch (expression->op) {
        case T_PLUS:
            return interval_add(alo, ahi, blo, bhi, lo, hi);
        case T_MINUS:
            return interval_sub(alo, ahi, blo, bhi, lo, hi);
        case T_STAR:
            return interval_mul(alo, ahi, blo, bhi, lo, hi);
        case T_SLASH:
            return interval_div(alo, ahi, blo, bhi, lo, hi);
        case T_PERCENT:
            return interval_mod(alo, ahi, blo, bhi, lo, hi);
        default:
            return 0;
        }
    default:
        return 0;
    }
}

static void range_set(const char *name, int64_t value) {
    for (int i = range_count - 1; i >= 0; i--) {
        if (strcmp(range_name[i], name) == 0) {
            range_value[i] = value;
            range_valid[i] = 1;
            return;
        }
    }
    if (range_count < RANGE_MAX) {
        range_name[range_count] = name;
        range_value[range_count] = value;
        range_valid[range_count] = 1;
        range_count++;
    }
}

static void range_unset(const char *name) {
    for (int i = range_count - 1; i >= 0; i--) {
        if (strcmp(range_name[i], name) == 0) {
            range_valid[i] = 0;
            return;
        }
    }
}

static int range_get(const char *name, int64_t *value) {
    for (int i = range_count - 1; i >= 0; i--) {
        if (strcmp(range_name[i], name) == 0) {
            if (!range_valid[i]) {
                return 0;
            }
            *value = range_value[i];
            return 1;
        }
    }
    return 0;
}

static void range_clear(void) { range_count = 0; }

static void loop_deactivate(const char *name) {
    for (int i = loop_count - 1; i >= 0; i--) {
        if (strcmp(loop_name[i], name) == 0 ||
            (loop_bound[i] != NULL && strcmp(loop_bound[i], name) == 0)) {
            loop_active[i] = 0;
        }
    }
}

static int loop_index_safe(const Codegen *codegen, const char *array,
                           const Expr *index) {
    int64_t size;
    int64_t lo;
    int64_t hi;
    if (!array_unique_size(codegen, array, &size)) {
        return 0;
    }
    if (!index_interval(index, &lo, &hi)) {
        return 0;
    }
    return lo >= 0 && hi < size;
}

static int expr_contains_call(const Expr *expression) {
    int i;
    if (expression == NULL) {
        return 0;
    }
    if (expression->kind == E_CALL) {
        return 1;
    }
    if (expr_contains_call(expression->a)) {
        return 1;
    }
    if (expr_contains_call(expression->b)) {
        return 1;
    }
    for (i = 0; i < expression->argc; i++) {
        if (expr_contains_call(expression->args[i])) {
            return 1;
        }
    }
    return 0;
}

static int body_safe_for_tracking(Stmt **body, int count, const char *vname,
                                  const char *bname, int desc, int depth) {
    int i;
    for (i = 0; i < count; i++) {
        const Stmt *statement = body[i];
        if (statement == NULL) {
            return 0;
        }
        if (expr_contains_call(statement->expr) ||
            expr_contains_call(statement->index) ||
            expr_contains_call(statement->target)) {
            return 0;
        }
        switch (statement->kind) {
        case S_ASSIGN: {
            const Expr *rhs = statement->expr;
            if (bname != NULL && strcmp(statement->name, bname) == 0) {
                return 0;
            }
            if (strcmp(statement->name, vname) == 0) {
                if (depth != 0 || rhs == NULL || rhs->kind != E_BIN) {
                    return 0;
                }
                if (rhs->op != (desc ? T_MINUS : T_PLUS)) {
                    return 0;
                }
                if (rhs->a == NULL || rhs->a->kind != E_VAR ||
                    rhs->a->text == NULL ||
                    strcmp(rhs->a->text, vname) != 0) {
                    return 0;
                }
                if (rhs->b == NULL || rhs->b->kind != E_INT || rhs->b->ival != 1) {
                    return 0;
                }
            }
            break;
        }
        case S_IF:
            if (!body_safe_for_tracking(statement->body, statement->body_count,
                                        vname, bname, desc, depth + 1)) {
                return 0;
            }
            if (!body_safe_for_tracking(statement->else_body, statement->else_count,
                                        vname, bname, desc, depth + 1)) {
                return 0;
            }
            break;
        case S_WHILE:
            if (!body_safe_for_tracking(statement->body, statement->body_count,
                                        vname, bname, desc, depth + 1)) {
                return 0;
            }
            break;
        default:
            break;
        }
    }
    return 1;
}

static int loop_enter(const Stmt *statement) {
    const Expr *condition = statement->expr;
    const char *name;
    const char *bound = NULL;
    int64_t limit;
    int64_t start;
    int le;
    int desc;
    if (condition == NULL || condition->kind != E_BIN) {
        return 0;
    }
    if (condition->op != T_LT && condition->op != T_LE &&
        condition->op != T_GT && condition->op != T_GE) {
        return 0;
    }
    if (condition->a->kind != E_VAR || condition->a->type != TY_INT) {
        return 0;
    }
    if (!const_index_value(condition->b, &limit)) {
        if (condition->b->kind != E_VAR ||
            condition->b->type != TY_INT ||
            !range_get(condition->b->text, &limit)) {
            return 0;
        }
        bound = condition->b->text;
    }
    if (limit < 0) {
        return 0;
    }
    if (!range_get(condition->a->text, &start) || start < 0) {
        return 0;
    }
    desc = condition->op == T_GT || condition->op == T_GE;
    if (desc) {
        if (condition->op == T_GT ? start <= limit : start < limit) {
            return 0;
        }
    } else if (condition->op == T_LT ? start >= limit : start > limit) {
        return 0;
    }
    if (loop_count >= LOOP_MAX) {
        return 0;
    }
    name = condition->a->text;
    if (!body_safe_for_tracking(statement->body, statement->body_count, name,
                                bound, desc, 0)) {
        return 0;
    }
    le = condition->op == T_LE || condition->op == T_GE;
    loop_name[loop_count] = name;
    loop_bound[loop_count] = bound;
    loop_start[loop_count] = start;
    loop_limit[loop_count] = limit;
    loop_le[loop_count] = le;
    loop_desc[loop_count] = desc;
    loop_active[loop_count] = 1;
    loop_step[loop_count] = 1;
    for (int s = 0; s < statement->body_count; s++) {
        const Expr *e = statement->body[s]->expr;
        if (e != NULL && e->kind == E_BIN && e->op == T_PLUS &&
            e->a != NULL && e->a->kind == E_VAR &&
            e->a->text != NULL && strcmp(e->a->text, name) == 0 &&
            e->b != NULL && e->b->kind == E_INT) {
            loop_step[loop_count] = e->b->ival;
            break;
        }
        if (e != NULL && e->kind == E_BIN && e->op == T_MINUS &&
            e->a != NULL && e->a->kind == E_VAR &&
            e->a->text != NULL && strcmp(e->a->text, name) == 0 &&
            e->b != NULL && e->b->kind == E_INT) {
            loop_step[loop_count] = -e->b->ival;
            break;
        }
    }
    loop_count++;
    return 1;
}

static int guard_bound(const Expr *comparison, const char **name,
                       int64_t *lo, int64_t *hi, int *any) {
    int op;
    const Expr *variable;
    int64_t value;
    if (comparison == NULL || comparison->kind != E_BIN) {
        return 0;
    }
    op = comparison->op;
    if (op != T_LT && op != T_LE && op != T_GT && op != T_GE) {
        return 0;
    }
    if (comparison->a != NULL && comparison->a->kind == E_VAR &&
        comparison->a->type == TY_INT && comparison->a->text != NULL &&
        comparison->b != NULL && comparison->b->kind == E_INT) {
        variable = comparison->a;
        value = comparison->b->ival;
    } else if (comparison->b != NULL && comparison->b->kind == E_VAR &&
               comparison->b->type == TY_INT && comparison->b->text != NULL &&
               comparison->a != NULL && comparison->a->kind == E_INT) {
        variable = comparison->b;
        value = comparison->a->ival;
        if (op == T_LT) op = T_GT;
        else if (op == T_LE) op = T_GE;
        else if (op == T_GT) op = T_LT;
        else op = T_LE;
    } else {
        return 0;
    }
    if (value < -IV_LIMIT || value > IV_LIMIT) {
        return 0;
    }
    if (*any && strcmp(*name, variable->text) != 0) {
        return 0;
    }
    if (!*any) {
        *name = variable->text;
        *lo = -IV_LIMIT;
        *hi = IV_LIMIT;
        *any = 1;
    }
    if (op == T_LT) {
        if (value - 1 < *hi) *hi = value - 1;
    } else if (op == T_LE) {
        if (value < *hi) *hi = value;
    } else if (op == T_GT) {
        if (value + 1 > *lo) *lo = value + 1;
    } else if (value > *lo) {
        *lo = value;
    }
    return 1;
}

static int guard_scan(const Expr *current, const char **name,
                      int64_t *lo, int64_t *hi, int *any) {
    if (current == NULL) {
        return 0;
    }
    if (current->kind == E_BIN && current->op == T_AND) {
        if (!guard_scan(current->a, name, lo, hi, any)) {
            return 0;
        }
        return guard_scan(current->b, name, lo, hi, any);
    }
    return guard_bound(current, name, lo, hi, any);
}

static int guard_enter(const Expr *condition) {
    const char *name = NULL;
    int64_t lo = -IV_LIMIT;
    int64_t hi = IV_LIMIT;
    int any = 0;
    if (expr_contains_call(condition)) {
        return 0;
    }
    guard_scan(condition, &name, &lo, &hi, &any);
    if (!any || loop_count >= LOOP_MAX || lo < 0 || hi > IV_LIMIT || lo > hi) {
        return 0;
    }
    loop_name[loop_count] = name;
    loop_bound[loop_count] = NULL;
    loop_start[loop_count] = lo;
    loop_limit[loop_count] = hi;
    loop_le[loop_count] = 1;
    loop_desc[loop_count] = 0;
    loop_active[loop_count] = 1;
    loop_step[loop_count] = 1;
    loop_count++;
    return 1;
}

static int counter_update(const char *name, const Expr *expression) {
    int k;
    if (expression == NULL || expression->kind != E_BIN) {
        return 0;
    }
    if (expression->op != T_PLUS && expression->op != T_MINUS) {
        return 0;
    }
    if (expression->a == NULL || expression->a->kind != E_VAR ||
        expression->a->text == NULL ||
        strcmp(expression->a->text, name) != 0) {
        return 0;
    }
    if (expression->b == NULL || expression->b->kind != E_INT) {
        return 0;
    }
    for (k = loop_count - 1; k >= 0; k--) {
        if (!loop_active[k] || strcmp(loop_name[k], name) != 0) {
            continue;
        }
        loop_step[k] = expression->b->ival;
        if (expression->op == T_PLUS) {
            if (loop_desc[k]) {
                return 0;
            }
            if (loop_le[k] && loop_limit[k] == INT64_MAX) {
                return 0;
            }
            return 1;
        }
        if (!loop_desc[k]) {
            return 0;
        }
        return 1;
    }
    return 0;
}

static int is_builtin_call(const char *name) {
    static const char *builtins[] = {
        "cetak", "cetak_teks", "tulis_teks", "tulis_galat",
        "tulis_galat_int", "tulis_byte", "panjang", "byte_teks",
        "teks_eq", "keluar", "argc", "arg", "baca_file", "tulis_arr",
        "alokasi_teks", "teks_salin", "teks_gabung", "bebas_teks",
        "daftar_baru", "daftar_dorong", "daftar_ambil", "daftar_ubah",
        "daftar_panjang", "daftar_bebas",
        NULL
    };
    for (int i = 0; builtins[i] != NULL; i++) {
        if (strcmp(name, builtins[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static const char *op_text(int op) {
    switch (op) {
    case T_PLUS: return "+";
    case T_MINUS: return "-";
    case T_STAR: return "*";
    case T_SLASH: return "/";
    case T_PERCENT: return "%";
    case T_LT: return "<";
    case T_GT: return ">";
    case T_LE: return "<=";
    case T_GE: return ">=";
    case T_EQ: return "==";
    case T_NE: return "!=";
    case T_AND: return "&&";
    case T_OR: return "||";
    case T_BANG: return "!";
    default: return "?";
    }
}

static int muldiv_code(int op) {
    if (op == T_SLASH) {
        return 1;
    }
    if (op == T_PERCENT) {
        return 2;
    }
    return 0;
}

static void emit_c_string(Buf *buffer, const char *text) {
    buf_char(buffer, '"');
    for (const unsigned char *cursor = (const unsigned char *)text;
         *cursor != '\0'; cursor++) {
        switch (*cursor) {
        case '"': buf_append(buffer, "\\\""); break;
        case '\\': buf_append(buffer, "\\\\"); break;
        case '\n': buf_append(buffer, "\\n"); break;
        case '\r': buf_append(buffer, "\\r"); break;
        case '\t': buf_append(buffer, "\\t"); break;
        default:
            if (*cursor < 0x20 || *cursor > 0x7e) {
                buf_printf(buffer, "\\%03o", (unsigned)*cursor);
            } else {
                buf_char(buffer, (char)*cursor);
            }
        }
    }
    buf_char(buffer, '"');
}

static void need_args(Expr *call, int expected, const char *name) {
    if (call->argc != expected) {
        die("builtin %s expects %d argument(s)", name, expected);
    }
}

static void emit_expr(Buf *buffer, Expr *expression, Codegen *codegen);

static int expr_has_call(const Expr *expression) {
    if (expression == NULL) {
        return 0;
    }
    if (expression->kind == E_CALL) {
        return 1;
    }
    if (expression->kind == E_BIN) {
        return expr_has_call(expression->a) || expr_has_call(expression->b);
    }
    if (expression->kind == E_UN || expression->kind == E_FIELD ||
        expression->kind == E_INDEX) {
        return expr_has_call(expression->a);
    }
    if (expression->kind == E_INIT) {
        for (int i = 0; i < expression->argc; i++) {
            if (expr_has_call(expression->args[i])) {
                return 1;
            }
        }
    }
    return 0;
}

static void emit_seq_bin(Buf *buffer, Expr *expression, Codegen *codegen) {
    int id = codegen->seq_id;
    codegen->seq_id += 1;
    buf_printf(buffer, "({ int64_t alir_seq_a%d = ", id);
    emit_expr(buffer, expression->a, codegen);
    buf_printf(buffer, "; int64_t alir_seq_b%d = ", id);
    emit_expr(buffer, expression->b, codegen);
    buf_append(buffer, "; ");
    int op = expression->op;
    if (codegen->fast_mode) {
        buf_printf(buffer, "alir_seq_a%d %s alir_seq_b%d",
                   id, op_text(op), id);
    } else if (op == T_PLUS || op == T_MINUS) {
        buf_printf(buffer, "alir_addsub(alir_seq_a%d, (int64_t)%d, alir_seq_b%d)",
                   id, op == T_PLUS ? 0 : 1, id);
    } else {
        buf_printf(buffer, "alir_muldivmod(alir_seq_a%d, (int64_t)%d, alir_seq_b%d)",
                   id, muldiv_code(op), id);
    }
    buf_append(buffer, "; })");
}

static void emit_c_type(Buf *buffer, Type type) {
    StructDef *definition = struct_by_type(type);
    if (definition != NULL) {
        buf_append(buffer, "alir_st_");
        buf_append(buffer, definition->name);
    } else if (type == TY_PTR || type == TY_DAFTAR) {
        buf_append(buffer, "void *");
    } else {
        buf_append(buffer, "int64_t");
    }
}

/* User identifiers are prefixed with u_ in generated C, matching
 * compiler.alir, so they cannot collide with C functions/libc builtins
 * (e.g. log, exp) or runtime helpers. */
static void buf_user(Buf *buffer, const char *name) {
    buf_append(buffer, "u_");
    buf_append(buffer, name);
}

static char *user_name_dup(const char *name) {
    size_t length = strlen(name);
    char *copy = (char *)malloc(length + 3);
    if (copy == NULL) {
        die("out of memory");
    }
    copy[0] = 'u';
    copy[1] = '_';
    memcpy(copy + 2, name, length + 1);
    return copy;
}

#define SEQ_SUBST_MAX 4096
static Expr *seq_subst_expr[SEQ_SUBST_MAX];
static int seq_subst_id[SEQ_SUBST_MAX];
static int seq_subst_index[SEQ_SUBST_MAX];
static int seq_subst_count;

static int call_array_arg(const Expr *call, int index) {
    if (call == NULL || call->text == NULL || index < 0 ||
        index >= call->argc || call->args[index] == NULL ||
        call->args[index]->kind != E_VAR) {
        return 0;
    }
    if (strcmp(call->text, "tulis_arr") == 0 && index == 0) {
        return 1;
    }
    if (strcmp(call->text, "baca_file") == 0 && index == 1) {
        return 1;
    }
    if (strcmp(call->text, "teks_dari_arr") == 0 && index == 0) {
        return 1;
    }
    return 0;
}

static void emit_seq_cmp(Buf *buffer, Expr *expression, Codegen *codegen) {
    int id = codegen->seq_id;
    codegen->seq_id += 1;
    buf_printf(buffer, "({ int64_t alir_seq_a%d = (int64_t)(intptr_t)(", id);
    emit_expr(buffer, expression->a, codegen);
    buf_printf(buffer, "); int64_t alir_seq_b%d = (int64_t)(intptr_t)(", id);
    emit_expr(buffer, expression->b, codegen);
    buf_append(buffer, "); ");
    if ((expression->op == T_EQ || expression->op == T_NE) &&
        expression->a->type == TY_TEKS) {
        if (expression->op == T_NE) {
            buf_printf(buffer,
                       "!alir_teks_eq((const char *)(intptr_t)alir_seq_a%d, "
                       "(const char *)(intptr_t)alir_seq_b%d)",
                       id, id);
        } else {
            buf_printf(buffer,
                       "alir_teks_eq((const char *)(intptr_t)alir_seq_a%d, "
                       "(const char *)(intptr_t)alir_seq_b%d)",
                       id, id);
        }
    } else {
        buf_printf(buffer, "(alir_seq_a%d %s alir_seq_b%d)", id,
                   op_text(expression->op), id);
    }
    buf_append(buffer, "; })");
}

static void emit_call_inner(Buf *buffer, Expr *call, Codegen *codegen) {
    const char *name = call->text;
    if (strcmp(name, "cetak") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "printf(\"%lld\\n\", (long long)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "cetak_teks") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "printf(\"%s\\n\", alir_teks_check((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), \"cetak_teks\"))");
        return;
    }
    if (strcmp(name, "tulis_teks") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "fputs(alir_teks_check((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), \"tulis_teks\"), stdout)");
        return;
    }
    if (strcmp(name, "tulis_galat") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "fputs(alir_teks_check((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), \"tulis_galat\"), stderr)");
        return;
    }
    if (strcmp(name, "tulis_galat_int") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "fprintf(stderr, \"%lld\", (long long)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "tulis_byte") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "alir_tulis_byte((int64_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "panjang") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "alir_teks_panjang((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "byte_teks") == 0) {
        need_args(call, 2, name);
        buf_append(buffer, "alir_byte_teks((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), (int64_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "teks_eq") == 0) {
        need_args(call, 2, name);
        buf_append(buffer, "alir_teks_eq((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), (const char *)(intptr_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "keluar") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "alir_keluar((int64_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "argc") == 0) {
        need_args(call, 0, name);
        codegen->uses_arg = 1;
        buf_append(buffer, "alir_argc");
        return;
    }
    if (strcmp(name, "arg") == 0) {
        need_args(call, 1, name);
        codegen->uses_arg = 1;
        buf_append(buffer, "alir_arg((int64_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "alokasi_teks") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "alir_alokasi_teks((int64_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "teks_salin") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "(int64_t)(intptr_t)alir_teks_salin((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "teks_gabung") == 0) {
        need_args(call, 2, name);
        buf_append(buffer, "(int64_t)(intptr_t)alir_teks_gabung((const char *)(intptr_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "), (const char *)(intptr_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "bebas_teks") == 0) {
        need_args(call, 1, name);
        if (call->args[0]->kind != E_VAR) {
            die("bebas_teks needs a text variable");
        }
        buf_append(buffer, "alir_bebas_teks(&(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "alok") == 0) {
        need_args(call, 1, name);
        buf_append(buffer, "alir_alok((int64_t)(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "bebas") == 0) {
        need_args(call, 1, name);
        if (call->args[0]->kind != E_VAR) {
            die("bebas needs a pointer variable");
        }
        buf_append(buffer, "alir_bebas(&(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "ptr_set") == 0) {
        need_args(call, 3, name);
        buf_append(buffer, "alir_ptr_set(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", (int64_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "), (int64_t)(");
        emit_expr(buffer, call->args[2], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "ptr_byte") == 0) {
        need_args(call, 2, name);
        buf_append(buffer, "alir_ptr_byte(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", (int64_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "teks_dari_arr") == 0) {
        need_args(call, 3, name);
        if (call->args[0]->kind != E_VAR) {
            die("teks_dari_arr: first argument must be an array name");
        }
        buf_append(buffer, "(int64_t)(intptr_t)alir_teks_dari_arr(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[2], codegen);
        buf_append(buffer, ", (int64_t)(sizeof(");
        buf_user(buffer, call->args[0]->text);
        buf_append(buffer, ")/sizeof(");
        buf_user(buffer, call->args[0]->text);
        buf_append(buffer, "[0])))");
        return;
    }
    if (strcmp(name, "daftar_baru") == 0) {
        need_args(call, 0, name);
        buf_append(buffer, "alir_daftar_baru()");
        return;
    }
    if (strcmp(name, "daftar_dorong") == 0) {
        need_args(call, 2, name);
        buf_append(buffer, "alir_daftar_dorong(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", (int64_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "daftar_ubah") == 0) {
        need_args(call, 3, name);
        buf_append(buffer, "alir_daftar_ubah(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", (int64_t)(");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, "), (int64_t)(");
        emit_expr(buffer, call->args[2], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "daftar_ambil") == 0 || strcmp(name, "daftar_panjang") == 0) {
        need_args(call, strcmp(name, "daftar_ambil") == 0 ? 2 : 1, name);
        buf_append(buffer, strcmp(name, "daftar_ambil") == 0 ? "alir_daftar_ambil(" : "alir_daftar_panjang(");
        emit_expr(buffer, call->args[0], codegen);
        if (call->argc == 2) {
            buf_append(buffer, ", (int64_t)(");
            emit_expr(buffer, call->args[1], codegen);
            buf_append(buffer, ")");
        }
        buf_append(buffer, ")");
        return;
    }
    if (strcmp(name, "daftar_bebas") == 0) {
        need_args(call, 1, name);
        if (call->args[0]->kind != E_VAR) die("daftar_bebas needs a daftar_int variable");
        buf_append(buffer, "alir_daftar_bebas(&(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, "))");
        return;
    }
    if (strcmp(name, "baca_file") == 0) {
        need_args(call, 3, name);
        if (call->args[1]->kind != E_VAR) {
            die("baca_file: second argument must be an array name");
        }
        codegen->uses_baca_file = 1;
        buf_append(buffer, "alir_baca_file(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[2], codegen);
        buf_append(buffer, ", (int64_t)(sizeof(");
        buf_user(buffer, call->args[1]->text);
        buf_append(buffer, ")/sizeof(");
        buf_user(buffer, call->args[1]->text);
        buf_append(buffer, "[0])))");
        return;
    }
    if (strcmp(name, "tulis_arr") == 0) {
        need_args(call, 3, name);
        if (call->args[0]->kind != E_VAR) {
            die("tulis_arr: first argument must be an array name");
        }
        codegen->uses_tulis_arr = 1;
        buf_append(buffer, "alir_tulis_arr(");
        emit_expr(buffer, call->args[0], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[1], codegen);
        buf_append(buffer, ", ");
        emit_expr(buffer, call->args[2], codegen);
        buf_append(buffer, ", (int64_t)(sizeof(");
        buf_user(buffer, call->args[0]->text);
        buf_append(buffer, ")/sizeof(");
        buf_user(buffer, call->args[0]->text);
        buf_append(buffer, "[0])))");
        return;
    }
    if (!is_builtin_call(name)) {
        range_clear();
        loop_count = 0;
    }
    if (call->is_extern) {
        if (call->type == TY_INT) {
            buf_append(buffer, "(int64_t)(int32_t)");
        }
        buf_append(buffer, "alir_ext_");
        buf_append(buffer, name);
    } else {
        buf_user(buffer, name);
    }
    buf_char(buffer, '(');
    for (int i = 0; i < call->argc; i++) {
        if (i > 0) {
            buf_append(buffer, ", ");
        }
        emit_expr(buffer, call->args[i], codegen);
    }
    buf_char(buffer, ')');
}

static void emit_call(Buf *buffer, Expr *call, Codegen *codegen) {
    int i;
    int any = 0;
    int id;
    int base;
    if (call->argc >= 2) {
        for (i = 0; i < call->argc; i++) {
            if (expr_has_call(call->args[i])) {
                any = 1;
                break;
            }
        }
    }
    if (any == 0) {
        emit_call_inner(buffer, call, codegen);
        return;
    }
    base = seq_subst_count;
    if (base + call->argc > SEQ_SUBST_MAX) {
        die("expression too deeply nested");
    }
    if (!is_builtin_call(call->text)) {
        range_clear();
        loop_count = 0;
    }
    id = codegen->seq_id;
    codegen->seq_id += 1;
    buf_append(buffer, "({ ");
    for (i = 0; i < call->argc; i++) {
        if (call_array_arg(call, i)) {
            continue;
        }
        emit_c_type(buffer, call->args[i]->type);
        buf_printf(buffer, " alir_s%d_%d = ", id, i);
        emit_expr(buffer, call->args[i], codegen);
        buf_append(buffer, "; ");
        seq_subst_expr[seq_subst_count] = call->args[i];
        seq_subst_id[seq_subst_count] = id;
        seq_subst_index[seq_subst_count] = i;
        seq_subst_count++;
    }
    emit_call_inner(buffer, call, codegen);
    buf_append(buffer, "; })");
    seq_subst_count = base;
}

static void emit_expr(Buf *buffer, Expr *expression, Codegen *codegen) {
    int subst;
    for (subst = seq_subst_count - 1; subst >= 0; subst--) {
        if (seq_subst_expr[subst] == expression) {
            buf_printf(buffer, "alir_s%d_%d", seq_subst_id[subst],
                       seq_subst_index[subst]);
            return;
        }
    }
    switch (expression->kind) {
    case E_INT:
        if (expression->ival == INT64_MIN) {
            buf_append(buffer, "(-9223372036854775807LL - 1LL)");
        } else {
            buf_printf(buffer, "%lldLL", (long long)expression->ival);
        }
        break;
    case E_STR:
        buf_append(buffer, "((int64_t)(intptr_t)");
        emit_c_string(buffer, expression->text);
        buf_append(buffer, ")");
        break;
    case E_BOOL:
    case E_ENUM:
        buf_printf(buffer, "%lldLL", (long long)expression->ival);
        break;
    case E_VAR:
        buf_user(buffer, expression->text);
        break;
    case E_FIELD:
        buf_char(buffer, '(');
        emit_expr(buffer, expression->a, codegen);
        buf_append(buffer, ").alir_f_");
        buf_append(buffer, expression->text);
        break;
    case E_INDEX: {
        int64_t cval;
        check_static_index(codegen, expression->text, expression->a);
        if (static_index_in_bounds(codegen, expression->text, expression->a,
                                   &cval)) {
            buf_user(buffer, expression->text);
            buf_printf(buffer, "[%lld]", (long long)cval);
            break;
        }
        if (codegen->fast_mode) {
            buf_user(buffer, expression->text);
            buf_char(buffer, '[');
            emit_expr(buffer, expression->a, codegen);
            buf_char(buffer, ']');
            break;
        }
        if (loop_index_safe(codegen, expression->text, expression->a)) {
            buf_user(buffer, expression->text);
            buf_char(buffer, '[');
            emit_expr(buffer, expression->a, codegen);
            buf_char(buffer, ']');
            break;
        }
        buf_user(buffer, expression->text);
        buf_append(buffer, "[alir_idx((int64_t)(");
        emit_expr(buffer, expression->a, codegen);
        buf_append(buffer, "), (int64_t)(sizeof(");
        buf_user(buffer, expression->text);
        buf_append(buffer, ")/sizeof(");
        buf_user(buffer, expression->text);
        buf_append(buffer, "[0])))]");
        break;
    }
    case E_BIN:
        if ((expression->op == T_LT || expression->op == T_GT ||
             expression->op == T_LE || expression->op == T_GE ||
             expression->op == T_EQ || expression->op == T_NE) &&
            (expr_has_call(expression->a) || expr_has_call(expression->b))) {
            emit_seq_cmp(buffer, expression, codegen);
        } else if ((expression->op == T_PLUS || expression->op == T_MINUS ||
             expression->op == T_STAR || expression->op == T_SLASH ||
             expression->op == T_PERCENT) &&
            (expr_has_call(expression->a) || expr_has_call(expression->b))) {
            emit_seq_bin(buffer, expression, codegen);
        } else if (codegen->fast_mode &&
            (expression->op == T_PLUS || expression->op == T_MINUS ||
             expression->op == T_STAR || expression->op == T_SLASH ||
             expression->op == T_PERCENT)) {
            buf_char(buffer, '(');
            emit_expr(buffer, expression->a, codegen);
            buf_printf(buffer, " %s ", op_text(expression->op));
            emit_expr(buffer, expression->b, codegen);
            buf_char(buffer, ')');
        } else if (expression->op == T_PLUS || expression->op == T_MINUS) {
            buf_append(buffer, "alir_addsub(");
            emit_expr(buffer, expression->a, codegen);
            buf_printf(buffer, ", (int64_t)%d, ",
                       expression->op == T_PLUS ? 0 : 1);
            emit_expr(buffer, expression->b, codegen);
            buf_char(buffer, ')');
        } else if (expression->op == T_STAR ||
                   expression->op == T_SLASH ||
                   expression->op == T_PERCENT) {
            buf_append(buffer, "alir_muldivmod(");
            emit_expr(buffer, expression->a, codegen);
            buf_printf(buffer, ", (int64_t)%d, ",
                       muldiv_code(expression->op));
            emit_expr(buffer, expression->b, codegen);
            buf_char(buffer, ')');
        } else if ((expression->op == T_EQ || expression->op == T_NE) &&
                   expression->a->type == TY_TEKS) {
            if (expression->op == T_NE) {
                buf_append(buffer, "!(");
            }
            buf_append(buffer,
                       "alir_teks_eq((const char *)(intptr_t)(");
            emit_expr(buffer, expression->a, codegen);
            buf_append(buffer, "), (const char *)(intptr_t)(");
            emit_expr(buffer, expression->b, codegen);
            buf_append(buffer, "))");
            if (expression->op == T_NE) {
                buf_char(buffer, ')');
            }
        } else {
            buf_char(buffer, '(');
            emit_expr(buffer, expression->a, codegen);
            buf_printf(buffer, " %s ", op_text(expression->op));
            emit_expr(buffer, expression->b, codegen);
            buf_char(buffer, ')');
        }
        break;
    case E_UN:
        if (expression->op == T_MINUS) {
            if (codegen->fast_mode) {
                buf_append(buffer, "(-");
                emit_expr(buffer, expression->a, codegen);
                buf_char(buffer, ')');
            } else {
                buf_append(buffer, "alir_neg(");
                emit_expr(buffer, expression->a, codegen);
                buf_char(buffer, ')');
            }
        } else {
            buf_char(buffer, '(');
            buf_append(buffer, op_text(expression->op));
            emit_expr(buffer, expression->a, codegen);
            buf_char(buffer, ')');
        }
        break;
    case E_CALL:
        emit_call(buffer, expression, codegen);
        range_clear();
        break;
    case E_INIT:
        die("internal error: initializer list in expression");
        break;
    }
}

static void emit_indent(Buf *buffer, int level) {
    for (int i = 0; i < level; i++) {
        buf_append(buffer, "    ");
    }
}

static void emit_init_value(Buf *buffer, Expr *expression, const char *target,
                            Type type, Codegen *codegen, int level);

static void emit_init_list(Buf *buffer, Expr *expression, const char *target,
                           Type element_type, Codegen *codegen, int level) {
    for (int i = 0; i < expression->argc; i++) {
        Buf item;
        buf_init(&item);
        buf_append(&item, target);
        buf_printf(&item, "[%d]", i);
        emit_init_value(buffer, expression->args[i], item.data, element_type,
                        codegen, level);
        free(item.data);
    }
}

static void emit_init_value(Buf *buffer, Expr *expression, const char *target,
                            Type type, Codegen *codegen, int level) {
    if (is_struct_type(type)) {
        StructDef *definition = struct_by_type(type);
        if (expression->kind == E_INIT) {
            for (int i = 0; i < expression->argc; i++) {
                Buf item;
                buf_init(&item);
                buf_append(&item, target);
                buf_append(&item, ".alir_f_");
                buf_append(&item, definition->field_names[i]);
                emit_init_value(buffer, expression->args[i], item.data,
                                definition->field_types[i], codegen, level);
                free(item.data);
            }
            return;
        }
    }
    emit_indent(buffer, level);
    buf_append(buffer, target);
    buf_append(buffer, " = ");
    emit_expr(buffer, expression, codegen);
    buf_append(buffer, ";\n");
}

static void emit_body(Buf *buffer, Stmt **body, int count, Codegen *codegen,
                      int level);

static void emit_stmt(Buf *buffer, Stmt *statement, Codegen *codegen,
                      int level) {
    int64_t init_value;
    if (!codegen->fast_mode && statement->line > 0) {
        emit_indent(buffer, level);
        buf_printf(buffer, "alir_baris = %d;\n", statement->line);
    }
    switch (statement->kind) {
    case S_STATE:
        if (statement->is_global) {
            if (statement->expr != NULL) {
                if (statement->expr->kind == E_INIT) {
                    char *target = user_name_dup(statement->name);
                    if (statement->is_array) {
                        emit_init_list(buffer, statement->expr, target,
                                       statement->var_type, codegen, level);
                    } else {
                        emit_init_value(buffer, statement->expr, target,
                                        statement->var_type, codegen, level);
                    }
                    free(target);
                } else {
                    emit_indent(buffer, level);
                    buf_user(buffer, statement->name);
                    buf_append(buffer, " = ");
                    emit_expr(buffer, statement->expr, codegen);
                    buf_append(buffer, ";\n");
                }
            }
        } else {
            emit_indent(buffer, level);
            emit_c_type(buffer, statement->var_type);
            buf_char(buffer, ' ');
            buf_user(buffer, statement->name);
            if (statement->is_array) {
                buf_printf(buffer, "[%lld] = {0}",
                           (long long)statement->array_size);
            } else if (is_struct_type(statement->var_type)) {
                buf_append(buffer, " = {0}");
            } else {
                buf_append(buffer, " = 0");
            }
            buf_append(buffer, ";\n");
            if (statement->expr != NULL) {
                if (statement->expr->kind == E_INIT) {
                    char *target = user_name_dup(statement->name);
                    if (statement->is_array) {
                        emit_init_list(buffer, statement->expr, target,
                                       statement->var_type, codegen, level);
                    } else {
                        emit_init_value(buffer, statement->expr, target,
                                        statement->var_type, codegen, level);
                    }
                    free(target);
                } else {
                    emit_indent(buffer, level);
                    buf_user(buffer, statement->name);
                    buf_append(buffer, " = ");
                    emit_expr(buffer, statement->expr, codegen);
                    buf_append(buffer, ";\n");
                }
            }
        }
        if (!statement->is_array && statement->var_type == TY_INT &&
            statement->expr != NULL &&
            const_index_value(statement->expr, &init_value)) {
            range_set(statement->name, init_value);
        } else {
            range_unset(statement->name);
        }
        loop_deactivate(statement->name);
        break;
    case S_ASSIGN: {
        int unchecked = counter_update(statement->name, statement->expr);
        int saved_fast = codegen->fast_mode;
        emit_indent(buffer, level);
        buf_user(buffer, statement->name);
        buf_append(buffer, " = ");
        if (unchecked) {
            codegen->fast_mode = 1;
        }
        emit_expr(buffer, statement->expr, codegen);
        codegen->fast_mode = saved_fast;
        buf_append(buffer, ";\n");
        if (const_index_value(statement->expr, &init_value)) {
            range_set(statement->name, init_value);
        } else {
            range_unset(statement->name);
        }
        loop_deactivate(statement->name);
        break;
    }
    case S_FIELD_ASSIGN:
        emit_indent(buffer, level);
        emit_expr(buffer, statement->target, codegen);
        buf_append(buffer, " = ");
        emit_expr(buffer, statement->expr, codegen);
        buf_append(buffer, ";\n");
        break;
    case S_INDEX_ASSIGN: {
        int64_t cval;
        check_static_index(codegen, statement->name, statement->index);
        emit_indent(buffer, level);
        if (static_index_in_bounds(codegen, statement->name, statement->index,
                                   &cval)) {
            buf_user(buffer, statement->name);
            buf_printf(buffer, "[%lld] = ", (long long)cval);
            emit_expr(buffer, statement->expr, codegen);
            buf_append(buffer, ";\n");
            break;
        }
        if (codegen->fast_mode) {
            buf_user(buffer, statement->name);
            buf_char(buffer, '[');
            emit_expr(buffer, statement->index, codegen);
            buf_append(buffer, "] = ");
            emit_expr(buffer, statement->expr, codegen);
            buf_append(buffer, ";\n");
            break;
        }
        if (loop_index_safe(codegen, statement->name, statement->index)) {
            buf_user(buffer, statement->name);
            buf_char(buffer, '[');
            emit_expr(buffer, statement->index, codegen);
            buf_append(buffer, "] = ");
            emit_expr(buffer, statement->expr, codegen);
            buf_append(buffer, ";\n");
            break;
        }
        buf_user(buffer, statement->name);
        buf_append(buffer, "[alir_idx((int64_t)(");
        emit_expr(buffer, statement->index, codegen);
        buf_append(buffer, "), (int64_t)(sizeof(");
        buf_user(buffer, statement->name);
        buf_append(buffer, ")/sizeof(");
        buf_user(buffer, statement->name);
        buf_append(buffer, "[0])))] = ");
        emit_expr(buffer, statement->expr, codegen);
        buf_append(buffer, ";\n");
        break;
    }
    case S_IF: {
        int64_t cval;
        if (const_index_value(statement->expr, &cval)) {
            Buf dead;
            buf_init(&dead);
            if (cval != 0) {
                emit_indent(buffer, level);
                buf_append(buffer, "{\n");
                emit_body(buffer, statement->body, statement->body_count,
                          codegen, level + 1);
                emit_indent(buffer, level);
                buf_append(buffer, "}\n");
                emit_body(&dead, statement->else_body,
                          statement->else_count, codegen, level + 1);
            } else {
                emit_body(&dead, statement->body, statement->body_count,
                          codegen, level + 1);
                /* The dead then-branch must not leak facts into the else. */
                range_clear();
                if (statement->else_count > 0) {
                    emit_indent(buffer, level);
                    buf_append(buffer, "{\n");
                    emit_body(buffer, statement->else_body,
                              statement->else_count, codegen, level + 1);
                    emit_indent(buffer, level);
                    buf_append(buffer, "}\n");
                }
            }
            free(dead.data);
            range_clear();
            break;
        }
        emit_indent(buffer, level);
        buf_append(buffer, "if (");
        if (!codegen->fast_mode && statement->line > 0) {
            buf_printf(buffer, "(alir_baris = %d, ", statement->line);
        }
        emit_expr(buffer, statement->expr, codegen);
        if (!codegen->fast_mode && statement->line > 0) {
            buf_char(buffer, ')');
        }
        buf_append(buffer, ") {\n");
        emit_body(buffer, statement->body, statement->body_count, codegen,
                  level + 1);
        emit_indent(buffer, level);
        buf_char(buffer, '}');
        /* Facts learned in the then-branch do not hold in the else-branch. */
        range_clear();
        if (statement->else_count > 0) {
            buf_append(buffer, " else {\n");
            emit_body(buffer, statement->else_body, statement->else_count,
                      codegen, level + 1);
            emit_indent(buffer, level);
            buf_char(buffer, '}');
        }
        buf_append(buffer, "\n");
        range_clear();
        break;
    }
    case S_WHILE: {
        int pushed;
        int guarded;
        emit_indent(buffer, level);
        buf_append(buffer, "while (");
        if (!codegen->fast_mode && statement->line > 0) {
            buf_printf(buffer, "(alir_baris = %d, ", statement->line);
        }
        /* loop_enter reads the facts at loop entry; afterwards they are stale
         * because the condition is evaluated again after each iteration. */
        pushed = loop_enter(statement);
        guarded = guard_enter(statement->expr);
        range_clear();
        emit_expr(buffer, statement->expr, codegen);
        if (guarded && loop_count > 0) {
            loop_count--;
        }
        if (!codegen->fast_mode && statement->line > 0) {
            buf_char(buffer, ')');
        }
        buf_append(buffer, ") {\n");
        emit_body(buffer, statement->body, statement->body_count, codegen,
                  level + 1);
        if (pushed) {
            loop_count--;
        }
        emit_indent(buffer, level);
        buf_append(buffer, "}\n");
        range_clear();
        break;
    }
    case S_RETURN:
        emit_indent(buffer, level);
        buf_append(buffer, "return ");
        emit_expr(buffer, statement->expr, codegen);
        buf_append(buffer, ";\n");
        break;
    case S_EXPR:
        emit_indent(buffer, level);
        buf_append(buffer, "(void)(");
        emit_expr(buffer, statement->expr, codegen);
        buf_append(buffer, ");\n");
        break;
    }
}

static void emit_body(Buf *buffer, Stmt **body, int count, Codegen *codegen,
                      int level) {
    for (int i = 0; i < count; i++) {
        emit_stmt(buffer, body[i], codegen, level);
    }
}

static const char *BARIS_HELPER =
    "static _Thread_local int64_t alir_baris __attribute__((unused)) = 0;\n"
    "static inline void alir_gagal(void) {\n"
    "    if (alir_baris > 0) {\n"
    "        fprintf(stderr, \" (baris %lld)\", (long long)alir_baris);\n"
    "    }\n"
    "    fprintf(stderr, \"\\n\");\n"
    "    exit(1);\n"
    "}\n"
    "\n";

static const char *ARG_HELPER =
    "static int64_t alir_arg(int64_t index) {\n"
    "    if (index < 0 || index >= (int64_t)alir_argc) {\n"
    "        return (int64_t)(intptr_t)\"\";\n"
    "    }\n"
    "    return (int64_t)(intptr_t)alir_argv[index];\n"
    "}\n\n";

static const char *BACA_HELPER =
    "static int64_t alir_baca_file(int64_t path, int64_t *buffer, int64_t capacity, int64_t array_size) {\n"
    "    FILE *file;\n"
    "    const char *path_text;\n"
    "    size_t path_len;\n"
    "    unsigned char chunk[4096];\n"
    "    int64_t count = 0;\n"
    "    size_t got;\n"
    "    size_t k;\n"
    "    if ((const char *)(intptr_t)path == NULL || buffer == NULL || capacity < 0 || capacity > array_size) {\n"
    "        return -1;\n"
    "    }\n"
    "    path_text = alir_teks_check_len((const char *)(intptr_t)path, \"baca_file\", &path_len);\n"
    "    if (strlen(path_text) != path_len) {\n"
    "        return -1;\n"
    "    }\n"
    "    file = fopen(path_text, \"rb\");\n"
    "    if (file == NULL) {\n"
    "        return -1;\n"
    "    }\n"
    "    while ((got = fread(chunk, 1u, sizeof(chunk), file)) > 0) {\n"
    "        if ((uint64_t)got > (uint64_t)(capacity - count)) {\n"
    "            fclose(file);\n"
    "            return -1;\n"
    "        }\n"
    "        for (k = 0; k < got; k++) {\n"
    "            buffer[count] = (int64_t)chunk[k];\n"
    "            count++;\n"
    "        }\n"
    "    }\n"
    "    if (ferror(file)) {\n"
    "        fclose(file);\n"
    "        return -1;\n"
    "    }\n"
    "    fclose(file);\n"
    "    return count;\n"
    "}\n"
    "\n";

static const char *TULIS_ARR_HELPER =
    "static void alir_tulis_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t capacity) {\n"
    "    unsigned char chunk[4096];\n"
    "    int64_t i;\n"
    "    int64_t n;\n"
    "    int64_t k;\n"
    "    if (buffer == NULL || start < 0 || length < 0 || start > capacity || length > capacity - start) {\n"
    "        fprintf(stderr, \"alir: tulis_arr out of range\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    i = 0;\n"
    "    while (i < length) {\n"
    "        n = length - i;\n"
    "        if (n > 4096) {\n"
    "            n = 4096;\n"
    "        }\n"
    "        for (k = 0; k < n; k++) {\n"
    "            chunk[k] = (unsigned char)buffer[start + i + k];\n"
    "        }\n"
    "        (void)fwrite(chunk, 1u, (size_t)n, stdout);\n"
    "        i = i + n;\n"
    "    }\n"
    "}\n"
    "\n";

static const char *IDX_HELPER =
    "static inline int64_t alir_idx(int64_t index, int64_t size) {\n"
    "    if (index < 0 || index >= size) {\n"
    "        fprintf(stderr, \"alir: index out of range\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return index;\n"
    "}\n"
    "\n";

static const char *TEKS_CHECK_HELPER =
    "static inline __attribute__((always_inline)) const char *alir_teks_check_len(const char *text, const char *who, size_t *length) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (text == NULL) {\n"
    "        fprintf(stderr, \"alir: %s on null text\", who);\n"
    "        alir_gagal();\n"
    "    }\n"
    "    entry = alir_meta_lookup((uintptr_t)text);\n"
    "    if (entry != NULL) {\n"
    "        if (entry->kind == 4) {\n"
    "            fprintf(stderr, \"alir: %s on freed text\", who);\n"
    "            alir_gagal();\n"
    "        }\n"
    "        if (entry->kind != 3) {\n"
    "            fprintf(stderr, \"alir: %s on invalid text\", who);\n"
    "            alir_gagal();\n"
    "        }\n"
    "        *length = (size_t)entry->size;\n"
    "    } else {\n"
    "        *length = strlen(text);\n"
    "    }\n"
    "    return text;\n"
    "}\n"
    "\n"
    "static inline const char *alir_teks_check(const char *text, const char *who) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (text == NULL) {\n"
    "        fprintf(stderr, \"alir: %s on null text\", who);\n"
    "        alir_gagal();\n"
    "    }\n"
    "    entry = alir_meta_lookup((uintptr_t)text);\n"
    "    if (entry != NULL) {\n"
    "        if (entry->kind == 4) {\n"
    "            fprintf(stderr, \"alir: %s on freed text\", who);\n"
    "            alir_gagal();\n"
    "        }\n"
    "        if (entry->kind != 3) {\n"
    "            fprintf(stderr, \"alir: %s on invalid text\", who);\n"
    "            alir_gagal();\n"
    "        }\n"
    "    }\n"
    "    return text;\n"
    "}\n"
    "\n"
    "static inline int64_t alir_teks_panjang(const char *text) {\n"
    "    size_t length;\n"
    "    (void)alir_teks_check_len(text, \"panjang\", &length);\n"
    "    return (int64_t)length;\n"
    "}\n"
    "\n";

static const char *BYTE_TEKS_HELPER =
    "static inline int64_t alir_byte_teks(const char *text, int64_t index) {\n"
    "    size_t length;\n"
    "    text = alir_teks_check_len(text, \"byte_teks\", &length);\n"
    "    if (index < 0 || (uint64_t)index >= (uint64_t)length) {\n"
    "        fprintf(stderr, \"alir: byte_teks out of range\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return (int64_t)(unsigned char)text[index];\n"
    "}\n"
    "\n";

static const char *BYTE_EXIT_HELPER =
    "static inline int64_t alir_tulis_byte(int64_t value) {\n"
    "    if (value < 0 || value > 255) {\n"
    "        fprintf(stderr, \"alir: tulis_byte out of range\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return (int64_t)fputc((int)value, stdout);\n"
    "}\n"
    "\n"
    "static inline int64_t alir_keluar(int64_t code) {\n"
    "    if (code < 0 || code > 255) {\n"
    "        fprintf(stderr, \"alir: keluar out of range\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    exit((int)code);\n"
    "}\n"
    "\n";

static const char *TEKS_EQ_HELPER =
    "static inline int64_t alir_teks_eq(const char *a, const char *b) {\n"
    "    size_t la;\n"
    "    size_t lb;\n"
    "    a = alir_teks_check_len(a, \"teks_eq\", &la);\n"
    "    b = alir_teks_check_len(b, \"teks_eq\", &lb);\n"
    "    if (la != lb) {\n"
    "        return 0;\n"
    "    }\n"
    "    return (la == 0 || memcmp(a, b, la) == 0) ? 1 : 0;\n"
    "}\n"
    "\n";

static const char *ARR_TEKS_HELPER =
    "static inline const char *alir_teks_dari_arr(const int64_t *buffer, int64_t start, int64_t length, int64_t array_size) {\n"
    "    char *memory;\n"
    "    int64_t i;\n"
    "    if (buffer == NULL || start < 0 || length < 0 || start > array_size || length > array_size - start) {\n"
    "        fprintf(stderr, \"alir: teks_dari_arr di luar batas\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if ((uint64_t)length > (uint64_t)SIZE_MAX - 1u) {\n"
    "        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    memory = (char *)malloc((size_t)length + 1u);\n"
    "    if (memory == NULL) {\n"
    "        fprintf(stderr, \"alir: teks_dari_arr gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    for (i = 0; i < length; i++) {\n"
    "        int64_t value = buffer[start + i];\n"
    "        if (value < 0 || value > 255) {\n"
    "            fprintf(stderr, \"alir: teks_dari_arr bukan byte\");\n"
    "            alir_gagal();\n"
    "        }\n"
    "        memory[i] = (char)value;\n"
    "    }\n"
    "    memory[length] = '\\0';\n"
    "    alir_meta_set((uintptr_t)memory, length, 3);\n"
    "    return memory;\n"
    "}\n"
    "\n";

static const char *HEAP_HELPER =
    "static inline int64_t alir_alokasi_teks(int64_t n) {\n"
    "    char *memory;\n"
    "    if (n < 0) {\n"
    "        fprintf(stderr, \"alir: alokasi_teks ukuran negatif\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if ((uint64_t)n > (uint64_t)SIZE_MAX - 1u) {\n"
    "        fprintf(stderr, \"alir: alokasi_teks gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    memory = (char *)malloc((size_t)n + 1u);\n"
    "    if (memory == NULL) {\n"
    "        fprintf(stderr, \"alir: alokasi_teks gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    memset(memory, 0, (size_t)n + 1u);\n"
    "    alir_meta_set((uintptr_t)memory, 0, 3);\n"
    "    return (int64_t)(intptr_t)memory;\n"
    "}\n"
    "\n"
    "static inline const char *alir_teks_salin(const char *text) {\n"
    "    size_t length;\n"
    "    char *copy;\n"
    "    text = alir_teks_check_len(text, \"teks_salin\", &length);\n"
    "    copy = (char *)malloc(length + 1u);\n"
    "    if (copy == NULL) {\n"
    "        fprintf(stderr, \"alir: teks_salin gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    memcpy(copy, text, length + 1u);\n"
    "    alir_meta_set((uintptr_t)copy, (int64_t)length, 3);\n"
    "    return copy;\n"
    "}\n"
    "\n"
    "static inline const char *alir_teks_gabung(const char *a, const char *b) {\n"
    "    size_t la;\n"
    "    size_t lb;\n"
    "    char *joined;\n"
    "    a = alir_teks_check_len(a, \"teks_gabung\", &la);\n"
    "    b = alir_teks_check_len(b, \"teks_gabung\", &lb);\n"
    "    if (la > SIZE_MAX - lb - 1u) {\n"
    "        fprintf(stderr, \"alir: teks_gabung gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    joined = (char *)malloc(la + lb + 1u);\n"
    "    if (joined == NULL) {\n"
    "        fprintf(stderr, \"alir: teks_gabung gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    memcpy(joined, a, la);\n"
    "    memcpy(joined + la, b, lb + 1u);\n"
    "    alir_meta_set((uintptr_t)joined, (int64_t)(la + lb), 3);\n"
    "    return joined;\n"
    "}\n"
    "\n"
    "static inline int64_t alir_bebas_teks(int64_t *slot) {\n"
    "    const char *text;\n"
    "    alir_meta_entry *entry;\n"
    "    if (slot == NULL || *slot == 0) {\n"
    "        fprintf(stderr, \"alir: bebas_teks on null text\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    text = (const char *)(intptr_t)(*slot);\n"
    "    entry = alir_meta_lookup((uintptr_t)text);\n"
    "    if (entry == NULL) {\n"
    "        fprintf(stderr, \"alir: bebas_teks on non-heap text\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (entry->kind == 4) {\n"
    "        fprintf(stderr, \"alir: bebas_teks on freed text\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (entry->kind != 3) {\n"
    "        fprintf(stderr, \"alir: bebas_teks on invalid text\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    free((void *)text);\n"
    "    entry->kind = 4;\n"
    "    entry->size = 0;\n"
    "    *slot = 0;\n"
    "    return 0;\n"
    "}\n"
    "\n";

static const char *PTR_HELPER =
    "#define ALIR_META_INIT_CAP 256u\n"
    "typedef struct {\n"
    "    uintptr_t key;\n"
    "    int64_t size;\n"
    "    unsigned char kind;\n"
    "} alir_meta_entry;\n"
    "static alir_meta_entry *alir_meta_slots;\n"
    "static size_t alir_meta_cap;\n"
    "static size_t alir_meta_used;\n"
    "\n"
    "static inline size_t alir_meta_hash(uintptr_t key) {\n"
    "    uint64_t value = (uint64_t)key;\n"
    "    value ^= value >> 33;\n"
    "    value *= UINT64_C(0xff51afd7ed558ccd);\n"
    "    value ^= value >> 33;\n"
    "    value *= UINT64_C(0xc4ceb9fe1a85ec53);\n"
    "    value ^= value >> 33;\n"
    "    return (size_t)value;\n"
    "}\n"
    "\n"
    "static inline size_t alir_meta_find(alir_meta_entry *slots, size_t cap, uintptr_t key) {\n"
    "    size_t index = alir_meta_hash(key) & (cap - 1u);\n"
    "    while (slots[index].kind != 0 && slots[index].key != key) {\n"
    "        index = (index + 1u) & (cap - 1u);\n"
    "    }\n"
    "    return index;\n"
    "}\n"
    "\n"
    "static inline void alir_meta_grow(void) {\n"
    "    alir_meta_entry *slots;\n"
    "    size_t cap;\n"
    "    size_t i;\n"
    "    if (alir_meta_cap > SIZE_MAX / 2u) {\n"
    "        fprintf(stderr, \"alir: tabel alokasi terlalu besar\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    cap = alir_meta_cap == 0 ? ALIR_META_INIT_CAP : alir_meta_cap * 2u;\n"
    "    slots = (alir_meta_entry *)calloc(cap, sizeof(alir_meta_entry));\n"
    "    if (slots == NULL) {\n"
    "        fprintf(stderr, \"alir: tabel alokasi gagal tumbuh\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    for (i = 0; i < alir_meta_cap; i++) {\n"
    "        if (alir_meta_slots[i].kind != 0) {\n"
    "            size_t target = alir_meta_find(slots, cap, alir_meta_slots[i].key);\n"
    "            slots[target] = alir_meta_slots[i];\n"
    "        }\n"
    "    }\n"
    "    free(alir_meta_slots);\n"
    "    alir_meta_slots = slots;\n"
    "    alir_meta_cap = cap;\n"
    "}\n"
    "\n"
    "static inline void alir_meta_set(uintptr_t key, int64_t size, unsigned char kind) {\n"
    "    size_t index;\n"
    "    if (alir_meta_cap == 0 || alir_meta_used + 1u > (alir_meta_cap / 4u) * 3u) {\n"
    "        alir_meta_grow();\n"
    "    }\n"
    "    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n"
    "    if (alir_meta_slots[index].kind == 0) {\n"
    "        alir_meta_slots[index].key = key;\n"
    "        alir_meta_used += 1u;\n"
    "    }\n"
    "    alir_meta_slots[index].size = size;\n"
    "    alir_meta_slots[index].kind = kind;\n"
    "}\n"
    "\n"
    "static inline alir_meta_entry *alir_meta_lookup(uintptr_t key) {\n"
    "    size_t index;\n"
    "    if (alir_meta_cap == 0) {\n"
    "        return NULL;\n"
    "    }\n"
    "    index = alir_meta_find(alir_meta_slots, alir_meta_cap, key);\n"
    "    if (alir_meta_slots[index].kind == 0) {\n"
    "        return NULL;\n"
    "    }\n"
    "    return &alir_meta_slots[index];\n"
    "}\n"
    "\n"
    "static inline void *alir_alok(int64_t n) {\n"
    "    void *p;\n"
    "    if (n < 0 || (uint64_t)n > (uint64_t)SIZE_MAX) {\n"
    "        fprintf(stderr, \"alir: alok ukuran tidak valid\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    p = calloc(1u, n == 0 ? 1u : (size_t)n);\n"
    "    if (p == NULL) {\n"
    "        fprintf(stderr, \"alir: alok gagal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    alir_meta_set((uintptr_t)p, n, 1);\n"
    "    return p;\n"
    "}\n"
    "\n"
    "static inline int64_t alir_bebas(void **slot) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (slot == NULL || *slot == NULL) {\n"
    "        fprintf(stderr, \"alir: bebas pada pointer kosong\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    entry = alir_meta_lookup((uintptr_t)(*slot));\n"
    "    if (entry == NULL) {\n"
    "        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (entry->kind == 2) {\n"
    "        fprintf(stderr, \"alir: bebas pada pointer yang sudah dibebaskan\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (entry->kind != 1) {\n"
    "        fprintf(stderr, \"alir: bebas pada pointer tidak dikenal\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    free(*slot);\n"
    "    entry->kind = 2;\n"
    "    entry->size = 0;\n"
    "    *slot = NULL;\n"
    "    return 0;\n"
    "}\n"
    "\n"
    "static __attribute__((noinline, unused)) int64_t alir_ptr_set(void *p, int64_t off, int64_t value) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (p == NULL || off < 0 || value < 0 || value > 255) {\n"
    "        fprintf(stderr, \"alir: ptr_set di luar batas\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    entry = alir_meta_lookup((uintptr_t)p);\n"
    "    if (entry == NULL || entry->kind != 1) {\n"
    "        if (entry != NULL && entry->kind == 2) {\n"
    "            fprintf(stderr, \"alir: ptr_set pada pointer yang sudah dibebaskan\");\n"
    "        } else {\n"
    "            fprintf(stderr, \"alir: ptr_set pada pointer tidak dikenal\");\n"
    "        }\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (off >= entry->size) {\n"
    "        fprintf(stderr, \"alir: ptr_set di luar batas\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    ((unsigned char *)p)[off] = (unsigned char)value;\n"
    "    return value;\n"
    "}\n"
    "\n"
    "static __attribute__((noinline, unused)) int64_t alir_ptr_byte(void *p, int64_t off) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (p == NULL || off < 0) {\n"
    "        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    entry = alir_meta_lookup((uintptr_t)p);\n"
    "    if (entry == NULL || entry->kind != 1) {\n"
    "        if (entry != NULL && entry->kind == 2) {\n"
    "            fprintf(stderr, \"alir: ptr_byte pada pointer yang sudah dibebaskan\");\n"
    "        } else {\n"
    "            fprintf(stderr, \"alir: ptr_byte pada pointer tidak dikenal\");\n"
    "        }\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (off >= entry->size) {\n"
    "        fprintf(stderr, \"alir: ptr_byte di luar batas\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return (int64_t)((unsigned char *)p)[off];\n"
    "}\n"
    "\n"
    "typedef struct { int64_t *data; int64_t len; int64_t cap; } alir_daftar;\n"
    "static inline void *alir_daftar_baru(void) {\n"
    "    alir_daftar *d = (alir_daftar *)calloc(1u, sizeof(alir_daftar));\n"
    "    if (d == NULL) { fprintf(stderr, \"alir: daftar_baru gagal\"); alir_gagal(); }\n"
    "    alir_meta_set((uintptr_t)d, 0, 5);\n"
    "    return (void *)d;\n"
    "}\n"
    "static inline alir_daftar *alir_daftar_check(void *h) {\n"
    "    alir_meta_entry *entry;\n"
    "    if (h == NULL) { fprintf(stderr, \"alir: daftar kosong\"); alir_gagal(); }\n"
    "    entry = alir_meta_lookup((uintptr_t)h);\n"
    "    if (entry == NULL || entry->kind != 5) {\n"
    "        if (entry != NULL && entry->kind == 6) {\n"
    "            fprintf(stderr, \"alir: daftar sudah dibebaskan\");\n"
    "        } else {\n"
    "            fprintf(stderr, \"alir: daftar tidak dikenal\");\n"
    "        }\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return (alir_daftar *)h;\n"
    "}\n"
    "static inline int64_t alir_daftar_dorong(void *h, int64_t v) {\n"
    "    alir_daftar *d = alir_daftar_check(h);\n"
    "    if (d->len == d->cap) {\n"
    "        int64_t nc = d->cap == 0 ? 4 : d->cap * 2;\n"
    "        int64_t *nd;\n"
    "        if (nc < d->cap || (uint64_t)nc > SIZE_MAX / sizeof(int64_t)) { fprintf(stderr, \"alir: daftar terlalu besar\"); alir_gagal(); }\n"
    "        nd = (int64_t *)realloc(d->data, (size_t)nc * sizeof(int64_t));\n"
    "        if (nd == NULL) { fprintf(stderr, \"alir: daftar gagal tumbuh\"); alir_gagal(); }\n"
    "        d->data = nd; d->cap = nc;\n"
    "    }\n"
    "    d->data[d->len++] = v; return v;\n"
    "}\n"
    "static inline int64_t alir_daftar_panjang(void *h) {\n"
    "    alir_daftar *d = alir_daftar_check(h);\n"
    "    return d->len;\n"
    "}\n"
    "static inline int64_t alir_daftar_ambil(void *h, int64_t i) {\n"
    "    alir_daftar *d = alir_daftar_check(h);\n"
    "    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n"
    "    return d->data[i];\n"
    "}\n"
    "static inline int64_t alir_daftar_ubah(void *h, int64_t i, int64_t v) {\n"
    "    alir_daftar *d = alir_daftar_check(h);\n"
    "    if (i < 0 || i >= d->len) { fprintf(stderr, \"alir: indeks daftar di luar batas\"); alir_gagal(); }\n"
    "    d->data[i] = v; return v;\n"
    "}\n"
    "static inline int64_t alir_daftar_bebas(void **slot) {\n"
    "    alir_daftar *d;\n"
    "    alir_meta_entry *entry;\n"
    "    if (slot == NULL || *slot == NULL) { fprintf(stderr, \"alir: daftar_bebas pada daftar kosong\"); alir_gagal(); }\n"
    "    entry = alir_meta_lookup((uintptr_t)(*slot));\n"
    "    if (entry == NULL || entry->kind != 5) {\n"
    "        if (entry != NULL && entry->kind == 6) {\n"
    "            fprintf(stderr, \"alir: daftar_bebas pada daftar yang sudah dibebaskan\");\n"
    "        } else {\n"
    "            fprintf(stderr, \"alir: daftar_bebas pada daftar tidak dikenal\");\n"
    "        }\n"
    "        alir_gagal();\n"
    "    }\n"
    "    d = (alir_daftar *)(*slot); free(d->data); free(d); entry->kind = 6; entry->size = 0; *slot = NULL; return 0;\n"
    "}\n"
    "\n";

static const char *ARITH_HELPER =
    "static inline int64_t alir_addsub(int64_t a, int64_t op, int64_t b) {\n"
    "    int64_t result;\n"
    "    if (op == 0) {\n"
    "        if (__builtin_add_overflow(a, b, &result)) {\n"
    "            fprintf(stderr, \"alir: integer overflow\");\n"
    "            alir_gagal();\n"
    "        }\n"
    "        return result;\n"
    "    }\n"
    "    if (__builtin_sub_overflow(a, b, &result)) {\n"
    "        fprintf(stderr, \"alir: integer overflow\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return result;\n"
    "}\n\n"
    "static inline int64_t alir_muldivmod(int64_t a, int64_t op, int64_t b) {\n"
    "    int64_t result;\n"
    "    if (op == 0) {\n"
    "        if (__builtin_mul_overflow(a, b, &result)) {\n"
    "            fprintf(stderr, \"alir: integer overflow\");\n"
    "            alir_gagal();\n"
    "        }\n"
    "        return result;\n"
    "    }\n"
    "    if (b == 0) {\n"
    "        if (op == 1) {\n"
    "            fprintf(stderr, \"alir: division by zero\");\n"
    "        } else {\n"
    "            fprintf(stderr, \"alir: modulo by zero\");\n"
    "        }\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (a == INT64_MIN && b == -1) {\n"
    "        fprintf(stderr, \"alir: integer overflow\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    if (op == 1) {\n"
    "        return a / b;\n"
    "    }\n"
    "    return a % b;\n"
    "}\n\n"
    "static inline int64_t alir_neg(int64_t value) {\n"
    "    if (value == INT64_MIN) {\n"
    "        fprintf(stderr, \"alir: integer overflow\");\n"
    "        alir_gagal();\n"
    "    }\n"
    "    return -value;\n"
    "}\n\n";

/* ---- modul: ekspansi impor tingkat sumber ---- */

typedef struct {
    char **items;
    int count;
    int cap;
} PathList;

static char *dup_text(const char *text) {
    size_t length = strlen(text) + 1;
    char *copy = malloc(length);
    if (copy != NULL) {
        memcpy(copy, text, length);
    }
    return copy;
}

static void path_list_push(PathList *list, const char *path) {
    if (list->count == list->cap) {
        list->cap = list->cap == 0 ? 8 : list->cap * 2;
        list->items = realloc(list->items, sizeof(char *) * (size_t)list->cap);
        if (list->items == NULL) {
            die("out of memory");
        }
    }
    list->items[list->count] = dup_text(path);
    if (list->items[list->count] == NULL) {
        die("out of memory");
    }
    list->count++;
}

static int path_list_contains(const PathList *list, const char *path) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(list->items[i], path) == 0) {
            return 1;
        }
    }
    return 0;
}

static void path_list_pop(PathList *list) {
    if (list->count > 0) {
        list->count--;
        free(list->items[list->count]);
    }
}

static void path_list_free(PathList *list) {
    for (int i = 0; i < list->count; i++) {
        free(list->items[i]);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

static char *normalize_path(const char *path) {
    size_t n = strlen(path);
    char *out = malloc(n + 2);
    size_t olen = 0;
    size_t i = 0;
    size_t rootlen;
    if (out == NULL) {
        die("out of memory");
    }
    if (n > 0 && path[0] == '/') {
        out[olen++] = '/';
        i = 1;
    }
    rootlen = olen;
    while (i < n) {
        size_t start;
        size_t slen;
        while (i < n && path[i] == '/') {
            i++;
        }
        start = i;
        while (i < n && path[i] != '/') {
            i++;
        }
        slen = i - start;
        if (slen == 0) {
            break;
        }
        if (slen == 1 && path[start] == '.') {
            continue;
        }
        if (slen == 2 && path[start] == '.' && path[start + 1] == '.') {
            if (olen > rootlen) {
                while (olen > rootlen && out[olen - 1] != '/') {
                    olen--;
                }
                if (olen > rootlen && out[olen - 1] == '/') {
                    olen--;
                }
            }
            continue;
        }
        if (olen > 0 && out[olen - 1] != '/') {
            out[olen++] = '/';
        }
        memcpy(out + olen, path + start, slen);
        olen += slen;
    }
    out[olen] = '\0';
    if (olen == 0) {
        out[0] = '.';
        out[1] = '\0';
    }
    return out;
}

static char *read_import_file(const char *path, int from_line) {
    FILE *file = fopen(path, "rb");
    long size = 0;
    char *data;
    size_t got;
    if (file == NULL) {
        die("line %d: impor tidak bisa membaca file", from_line);
    }
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        die("line %d: impor tidak bisa membaca file", from_line);
    }
    data = malloc((size_t)size + 1);
    if (data == NULL) {
        die("out of memory");
    }
    got = fread(data, 1, (size_t)size, file);
    fclose(file);
    if (got != (size_t)size) {
        die("line %d: impor gagal membaca file", from_line);
    }
    if (memchr(data, '\0', (size_t)size) != NULL) {
        die("line %d: NUL byte di file impor", from_line);
    }
    data[size] = '\0';
    return data;
}

static void skip_space_comments(const char *source, size_t n, size_t *pos,
                                int *line) {
    for (;;) {
        while (*pos < n && (source[*pos] == ' ' || source[*pos] == '\t' ||
                            source[*pos] == '\r' || source[*pos] == '\n')) {
            if (source[*pos] == '\n') {
                (*line)++;
            }
            (*pos)++;
        }
        if (*pos < n && source[*pos] == '#') {
            while (*pos < n && source[*pos] != '\n') {
                (*pos)++;
            }
            continue;
        }
        break;
    }
}

static void expand_file(const char *path, Buf *out, PathList *active,
                        PathList *done, int from_line) {
    char *canonical = normalize_path(path);
    char *source;
    char *dir;
    const char *slash;
    size_t n;
    size_t i = 0;
    int line = 1;
    int seen_decl = 0;
    if (path_list_contains(active, canonical)) {
        die("line %d: impor siklus", from_line);
    }
    if (path_list_contains(done, canonical)) {
        free(canonical);
        return;
    }
    source = read_import_file(path, from_line);
    path_list_push(active, canonical);
    dir = malloc(strlen(path) + 1);
    if (dir == NULL) {
        die("out of memory");
    }
    slash = strrchr(path, '/');
    if (slash == NULL) {
        dir[0] = '\0';
    } else {
        size_t dl = (size_t)(slash - path) + 1;
        memcpy(dir, path, dl);
        dir[dl] = '\0';
    }
    n = strlen(source);
    while (i < n) {
        unsigned char c = (unsigned char)source[i];
        if (c == '\n') {
            buf_char(out, (char)c);
            line++;
            i++;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            buf_char(out, (char)c);
            i++;
            continue;
        }
        if (c == '#') {
            while (i < n && source[i] != '\n') {
                buf_char(out, source[i]);
                i++;
            }
            continue;
        }
        if (c == '"') {
            seen_decl = 1;
            buf_char(out, source[i]);
            i++;
            while (i < n) {
                char sc = source[i];
                buf_char(out, sc);
                i++;
                if (sc == '\\' && i < n) {
                    if (source[i] == '\n') {
                        line++;
                    }
                    buf_char(out, source[i]);
                    i++;
                    continue;
                }
                if (sc == '"') {
                    break;
                }
                if (sc == '\n') {
                    line++;
                }
            }
            continue;
        }
        if (c == '_' || isalpha(c)) {
            size_t start = i;
            size_t len;
            while (i < n && (isalnum((unsigned char)source[i]) || source[i] == '_')) {
                i++;
            }
            len = i - start;
            if (len == 5 && memcmp(source + start, "impor", 5) == 0) {
                size_t cap = 64;
                size_t rlen = 0;
                char *rel;
                char *child;
                if (seen_decl) {
                    die("line %d: impor harus sebelum deklarasi", line);
                }
                skip_space_comments(source, n, &i, &line);
                if (i >= n || source[i] != '"') {
                    die("line %d: impor butuh path string", line);
                }
                i++;
                rel = malloc(cap);
                if (rel == NULL) {
                    die("out of memory");
                }
                while (i < n && source[i] != '"') {
                    char rc = source[i];
                    if (rc == '\n') {
                        die("line %d: path impor tidak ditutup", line);
                    }
                    if (rc == '\\' && i + 1 < n) {
                        i++;
                        rc = source[i];
                    }
                    if (rlen + 1 >= cap) {
                        char *grown;
                        cap *= 2;
                        grown = realloc(rel, cap);
                        if (grown == NULL) {
                            die("out of memory");
                        }
                        rel = grown;
                    }
                    rel[rlen++] = rc;
                    i++;
                }
                if (i >= n) {
                    die("line %d: path impor tidak ditutup", line);
                }
                i++;
                rel[rlen] = '\0';
                if (rlen == 0) {
                    die("line %d: path impor kosong", line);
                }
                skip_space_comments(source, n, &i, &line);
                if (i >= n || source[i] != ';') {
                    die("line %d: impor butuh ';'", line);
                }
                i++;
                if (rel[0] == '/') {
                    child = dup_text(rel);
                    if (child == NULL) {
                        die("out of memory");
                    }
                } else {
                    size_t dl = strlen(dir);
                    child = malloc(dl + rlen + 1);
                    if (child == NULL) {
                        die("out of memory");
                    }
                    memcpy(child, dir, dl);
                    memcpy(child + dl, rel, rlen + 1);
                }
                expand_file(child, out, active, done, line);
                free(child);
                free(rel);
                continue;
            }
            seen_decl = 1;
            for (size_t k = start; k < i; k++) {
                buf_char(out, source[k]);
            }
            continue;
        }
        seen_decl = 1;
        buf_char(out, (char)c);
        i++;
    }
    free(dir);
    free(source);
    path_list_pop(active);
    path_list_push(done, canonical);
    free(canonical);
}

static char *expand_imports(const char *path) {
    Buf out;
    PathList active;
    PathList done;
    buf_init(&out);
    active.items = NULL;
    active.count = 0;
    active.cap = 0;
    done.items = NULL;
    done.count = 0;
    done.cap = 0;
    expand_file(path, &out, &active, &done, 0);
    path_list_free(&active);
    path_list_free(&done);
    if (out.data == NULL) {
        return dup_text("");
    }
    return out.data;
}

static void free_expr(Expr *expression) {
    if (expression == NULL) {
        return;
    }
    if (expression->kind == E_CALL || expression->kind == E_INIT) {
        for (int i = 0; i < expression->argc; i++) {
            free_expr(expression->args[i]);
        }
        free(expression->args);
    } else {
        free_expr(expression->a);
        free_expr(expression->b);
    }
    free(expression);
}

static void free_stmt(Stmt *statement) {
    if (statement == NULL) {
        return;
    }
    free_expr(statement->expr);
    free_expr(statement->index);
    free_expr(statement->target);
    for (int i = 0; i < statement->body_count; i++) {
        free_stmt(statement->body[i]);
    }
    free(statement->body);
    for (int i = 0; i < statement->else_count; i++) {
        free_stmt(statement->else_body[i]);
    }
    free(statement->else_body);
    free(statement);
}

static void free_stmt_array(Stmt **items, int count) {
    for (int i = 0; i < count; i++) {
        free_stmt(items[i]);
    }
    free(items);
}

int main(int argc, char **argv) {
    int fast_mode = 0;
    char *input_path;
    char *output_path;
    if (argc == 4 && strcmp(argv[1], "--fast") == 0) {
        fast_mode = 1;
        input_path = argv[2];
        output_path = argv[3];
    } else if (argc == 3) {
        input_path = argv[1];
        output_path = argv[2];
    } else {
        fprintf(stderr, "Usage: %s [--fast] <input.alir> <output.c>\n",
                argv[0]);
        return 2;
    }
    char *source = expand_imports(input_path);
    int token_count = 0;
    Token *tokens = lex_all(source, &token_count);

    Parser parser;
    parser.tokens = tokens;
    parser.count = token_count;
    parser.position = 0;
    parser.expr_depth = 0;
    parser.init_depth = 0;
    parser.funcs.items = NULL;
    parser.funcs.count = 0;
    parser.funcs.cap = 0;

    StmtList main_body;
    main_body.items = NULL;
    main_body.count = 0;
    main_body.cap = 0;
    parse_program(&parser, &main_body);
    if (!check(&parser, T_EOF)) {
        die("line %d: unexpected token after program", peek(&parser)->line);
    }

    for (int i = 0; i < main_body.count; i++) {
        if (main_body.items[i]->kind == S_STATE) {
            main_body.items[i]->is_global = 1;
        }
    }

    check_program(parser.funcs.items, parser.funcs.count, main_body.items,
                  main_body.count);


    Codegen codegen;
    codegen.uses_arg = 0;
    codegen.uses_baca_file = 0;
    codegen.uses_tulis_arr = 0;
    codegen.fast_mode = fast_mode;
    codegen.seq_id = 0;
    codegen.array_count = 0;
    for (int i = 0; i < main_body.count; i++) {
        collect_arrays_stmt(main_body.items[i], &codegen);
    }
    for (int i = 0; i < parser.funcs.count; i++) {
        Func *function = &parser.funcs.items[i];
        for (int j = 0; j < function->body_count; j++) {
            collect_arrays_stmt(function->body[j], &codegen);
        }
    }

    Buf structs;
    buf_init(&structs);
    for (int i = 0; i < struct_table_count; i++) {
        StructDef *definition = &struct_table[i];
        buf_printf(&structs, "typedef struct alir_st_%s {\n", definition->name);
        for (int j = 0; j < definition->field_count; j++) {
            buf_append(&structs, "    ");
            emit_c_type(&structs, definition->field_types[j]);
            buf_printf(&structs, " alir_f_%s;\n", definition->field_names[j]);
        }
        buf_printf(&structs, "} alir_st_%s;\n\n", definition->name);
    }

    Buf globals;
    buf_init(&globals);
    for (int i = 0; i < main_body.count; i++) {
        Stmt *statement = main_body.items[i];
        if (statement->kind == S_STATE && statement->is_global) {
            emit_c_type(&globals, statement->var_type);
            buf_append(&globals, " ");
            buf_user(&globals, statement->name);
            if (statement->is_array) {
                buf_printf(&globals, "[%lld];\n",
                           (long long)statement->array_size);
            } else {
                buf_append(&globals, ";\n");
            }
        }
    }

    Buf prototypes;
    buf_init(&prototypes);
    for (int i = 0; i < parser.funcs.count; i++) {
        Func *function = &parser.funcs.items[i];
        if (function->is_extern) {
            buf_append(&prototypes, "extern ");
            emit_c_type(&prototypes, function->ret_type);
            buf_printf(&prototypes, " alir_ext_%s(", function->name);
        } else {
            emit_c_type(&prototypes, function->ret_type);
            buf_append(&prototypes, " ");
            buf_user(&prototypes, function->name);
            buf_char(&prototypes, '(');
        }
        if (function->param_count == 0) {
            buf_append(&prototypes, "void");
        } else {
            for (int j = 0; j < function->param_count; j++) {
                if (j > 0) {
                    buf_append(&prototypes, ", ");
                }
                emit_c_type(&prototypes, function->param_types[j]);
                if (!function->is_extern) {
                    buf_append(&prototypes, " ");
                    buf_user(&prototypes, function->params[j]);
                }
            }
        }
        if (function->is_extern) {
            buf_printf(&prototypes, ") __asm__(\"%s\");\n", function->name);
        } else {
            buf_append(&prototypes, ");\n");
        }
    }
    if (prototypes.len > 0) {
        buf_append(&prototypes, "\n");
    }

    Buf definitions;
    buf_init(&definitions);
    for (int i = 0; i < parser.funcs.count; i++) {
        Func *function = &parser.funcs.items[i];
        if (function->is_extern) {
            continue;
        }
        emit_c_type(&definitions, function->ret_type);
        buf_append(&definitions, " ");
        buf_user(&definitions, function->name);
        buf_char(&definitions, '(');
        if (function->param_count == 0) {
            buf_append(&definitions, "void");
        } else {
            for (int j = 0; j < function->param_count; j++) {
                if (j > 0) {
                    buf_append(&definitions, ", ");
                }
                emit_c_type(&definitions, function->param_types[j]);
                buf_append(&definitions, " ");
                buf_user(&definitions, function->params[j]);
            }
        }
        buf_append(&definitions, ") {\n");
        for (int j = 0; j < function->param_count; j++) {
            buf_append(&definitions, "    (void)");
            buf_user(&definitions, function->params[j]);
            buf_append(&definitions, ";\n");
        }
        range_clear();
        loop_count = 0;
        emit_body(&definitions, function->body, function->body_count, &codegen,
                  1);
        range_clear();
        loop_count = 0;
        buf_append(&definitions, "    return ");
        if (is_struct_type(function->ret_type)) {
            buf_char(&definitions, '(');
            emit_c_type(&definitions, function->ret_type);
            buf_append(&definitions, "){0}");
        } else {
            buf_char(&definitions, '0');
        }
        buf_append(&definitions, ";\n}\n\n");
    }

    Buf main_buffer;
    buf_init(&main_buffer);
    emit_body(&main_buffer, main_body.items, main_body.count, &codegen, 1);

    Buf output;
    buf_init(&output);
    buf_append(&output,
               "#include <inttypes.h>\n"
               "#include <stdint.h>\n"
               "#include <stdio.h>\n"
               "#include <stdlib.h>\n"
               "#include <string.h>\n");
    for (int i = 0; i < include_count; i++) {
        buf_printf(&output, "#include <%s>\n", include_names[i]);
    }
    buf_append(&output, "\n");
    buf_append(&output, BARIS_HELPER);
    buf_append(&output, PTR_HELPER);
    buf_append(&output, IDX_HELPER);
    buf_append(&output, TEKS_CHECK_HELPER);
    buf_append(&output, BYTE_TEKS_HELPER);
    buf_append(&output, TEKS_EQ_HELPER);
    buf_append(&output, HEAP_HELPER);
    buf_append(&output, ARR_TEKS_HELPER);
    buf_append(&output, BYTE_EXIT_HELPER);
    buf_append(&output, ARITH_HELPER);
    if (codegen.uses_arg) {
        buf_append(&output, "static int alir_argc;\nstatic char **alir_argv;\n\n");
        buf_append(&output, ARG_HELPER);
    }
    if (codegen.uses_baca_file) {
        buf_append(&output, BACA_HELPER);
    }
    if (codegen.uses_tulis_arr) {
        buf_append(&output, TULIS_ARR_HELPER);
    }
    if (structs.len > 0) {
        buf_append(&output, structs.data);
    }
    if (globals.len > 0) {
        buf_append(&output, globals.data);
        buf_append(&output, "\n");
    }
    if (prototypes.len > 0) {
        buf_append(&output, prototypes.data);
    }
    if (definitions.len > 0) {
        buf_append(&output, definitions.data);
    }
    buf_append(&output, "int main(int argc, char **argv) {\n");
    buf_append(&output, "    (void)argc;\n    (void)argv;\n");
    if (codegen.uses_arg) {
        buf_append(&output, "    alir_argc = argc;\n    alir_argv = argv;\n");
    }
    if (main_buffer.len > 0) {
        buf_append(&output, main_buffer.data);
    }
    buf_append(&output, "    return 0;\n}\n");

    FILE *file = fopen(output_path, "wb");
    if (file == NULL) {
        perror(output_path);
        return 1;
    }
    if (fwrite(output.data, 1, output.len, file) != output.len) {
        die("failed writing %s", output_path);
    }
    if (fclose(file) != 0) {
        die("failed closing %s", output_path);
    }
    /* Success path frees all lexer/parser/codegen allocations; error paths
     * exit immediately through die() and let the OS reclaim them. */
    free_stmt_array(main_body.items, main_body.count);
    for (int i = 0; i < parser.funcs.count; i++) {
        free_stmt_array(parser.funcs.items[i].body,
                        parser.funcs.items[i].body_count);
    }
    free(parser.funcs.items);
    for (int i = 0; i < token_count; i++) {
        if (tokens[i].text != NULL) {
            free(tokens[i].text);
        }
    }
    free(tokens);
    free(source);
    free(structs.data);
    free(globals.data);
    free(prototypes.data);
    free(definitions.data);
    free(main_buffer.data);
    free(output.data);
    return 0;
}
