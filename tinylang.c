#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <math.h>

// ----------------------------- Lexer -----------------------------

typedef enum {
    TOK_EOF = 0,
    TOK_NUM,
    TOK_PLUS,   // +
    TOK_MINUS,  // -
    TOK_MUL,    // *
    TOK_DIV,    // /
    TOK_LPAREN, // (
    TOK_RPAREN, // )
    TOK_INVALID
} TokenType;

typedef struct {
    TokenType type;
    double    num;    // valid if type == TOK_NUM
    const char *start; // pointer into source (for error messages)
} Token;

typedef struct {
    const char *src;  // full source line
    const char *cur;  // current scanning position
} Lexer;

static void lexer_init(Lexer *L, const char *src) {
    L->src = src;
    L->cur = src;
}

static void skip_ws(Lexer *L) {
    while (isspace((unsigned char)*L->cur)) L->cur++;
}

static int isnumchar(int c) {
    return isdigit(c) || c == '.';
}

static Token make_token(Lexer *L, TokenType t, const char *start) {
    Token tok; tok.type = t; tok.num = 0.0; tok.start = start; return tok;
}

static Token lex_number(Lexer *L) {
    const char *start = L->cur;
    char *endptr = NULL;
    double val = strtod(L->cur, &endptr);
    L->cur = endptr;
    Token tok = make_token(L, TOK_NUM, start);
    tok.num = val;
    return tok;
}

static Token lexer_next(Lexer *L) {
    skip_ws(L);
    const char *start = L->cur;
    char c = *L->cur;
    if (c == '\0') return make_token(L, TOK_EOF, start);

    L->cur++;
    switch (c) {
        case '+': return make_token(L, TOK_PLUS,   start);
        case '-': return make_token(L, TOK_MINUS,  start);
        case '*': return make_token(L, TOK_MUL,    start);
        case '/': return make_token(L, TOK_DIV,    start);
        case '(': return make_token(L, TOK_LPAREN, start);
        case ')': return make_token(L, TOK_RPAREN, start);
        default:
            if (isdigit((unsigned char)c) || c == '.') {
                L->cur--; 
                return lex_number(L);
            }
            return make_token(L, TOK_INVALID, start);
    }
}

// ----------------------------- Parser -----------------------------
// Grammar (with precedence):
//   expr   := term ((PLUS|MINUS) term)*
//   term   := factor ((MUL|DIV) factor)*
//   factor := (PLUS|MINUS) factor | NUMBER | '(' expr ')'

typedef struct {
    Lexer lex;
    Token current;
    int   had_error;
    char  errmsg[128];
} Parser;

static void parser_init(Parser *P, const char *src) {
    lexer_init(&P->lex, src);
    P->current = lexer_next(&P->lex);
    P->had_error = 0;
    P->errmsg[0] = '\0';
}

static void error_at(Parser *P, const char *msg) {
    if (!P->had_error) {
        P->had_error = 1;
        snprintf(P->errmsg, sizeof(P->errmsg), "%s near '%.16s'", msg, P->current.start);
    }
}

static void advance(Parser *P) {
    P->current = lexer_next(&P->lex);
}

static double parse_expr(Parser *P); // forward

static double parse_factor(Parser *P) {
    Token t = P->current;
    switch (t.type) {
        case TOK_PLUS:
            advance(P);
            return parse_factor(P);
        case TOK_MINUS: {
            advance(P);
            double v = parse_factor(P);
            return -v;
        }
        case TOK_NUM: {
            double v = t.num;
            advance(P);
            return v;
        }
        case TOK_LPAREN: {
            advance(P);
            double v = parse_expr(P);
            if (P->current.type != TOK_RPAREN) {
                error_at(P, "Expected ')'");
                return 0.0;
            }
            advance(P);
            return v;
        }
        default:
            error_at(P, "Expected a number or '('");
            return 0.0;
    }
}

static double parse_term(Parser *P) {
    double v = parse_factor(P);
    while (!P->had_error) {
        TokenType t = P->current.type;
        if (t == TOK_MUL) {
            advance(P);
            v *= parse_factor(P);
        } else if (t == TOK_DIV) {
            advance(P);
            double rhs = parse_factor(P);
            if (rhs == 0.0) {
                error_at(P, "Division by zero");
                return 0.0;
            }
            v /= rhs;
        } else {
            break;
        }
    }
    return v;
}

static double parse_expr(Parser *P) {
    double v = parse_term(P);
    while (!P->had_error) {
        TokenType t = P->current.type;
        if (t == TOK_PLUS) {
            advance(P);
            v += parse_term(P);
        } else if (t == TOK_MINUS) {
            advance(P);
            v -= parse_term(P);
        } else {
            break;
        }
    }
    return v;
}

static int at_end(Parser *P) {
    return P->current.type == TOK_EOF;
}

// ----------------------------- REPL -----------------------------

static void trim_newline(char *s) {
    size_t n = strlen(s);
    if (n && (s[n-1] == '\n' || s[n-1] == '\r')) s[n-1] = '\0';
}

static int nearly_integer(double x) {
    double r = round(x);
    return fabs(x - r) < 1e-10;
}

int main(void) {
    printf("TinyLang REPL (Milestone 1)\n");
    printf("Type an arithmetic expression. Press Ctrl+D (Unix) or Ctrl+Z then Enter (Windows) to exit.\n\n");

    char line[1024];
    while (1) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) break;
        trim_newline(line);
        const char *p = line; while (isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;

        Parser P; parser_init(&P, line);
        double result = parse_expr(&P);
        if (!P.had_error && !at_end(&P)) {
            error_at(&P, "Unexpected input after expression");
        }

        if (P.had_error) {
            printf("Error: %s\n", P.errmsg[0] ? P.errmsg : "Parse error\n");
            continue;
        }

        if (nearly_integer(result)) {
            printf("= %.0f\n", round(result));
        } else {
            printf("= %.10g\n", result);
        }
    }

    printf("\nGoodbye!\n");
    return 0;
}
