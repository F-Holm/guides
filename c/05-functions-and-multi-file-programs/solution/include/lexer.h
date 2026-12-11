#ifndef LEXER_H
#define LEXER_H

enum token_kind {
    TOK_END,      /* end of input */
    TOK_NUMBER,   /* value is set */
    TOK_OP,       /* op is one of + - * / % ( ) */
    TOK_INVALID,  /* op holds the offending character */
    TOK_OVERFLOW, /* number does not fit in a long */
};

struct token {
    enum token_kind kind;
    char op;
    long value;
};

/* Starts tokenizing src. The string must outlive the lexer's use of it. */
void lexer_init(const char *src);

/* Returns the next token without consuming it. */
struct token lexer_peek(void);

/* Consumes and returns the next token. */
struct token lexer_next(void);

#endif /* LEXER_H */
