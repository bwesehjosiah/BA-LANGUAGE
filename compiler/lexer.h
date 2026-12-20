#ifndef BAL_LEXER_H
#define BAL_LEXER_H
#include <stddef.h>
typedef enum {
 BAL_T_EOF, BAL_T_NEWLINE, BAL_T_IDENTIFIER, BAL_T_NUMBER, BAL_T_STRING,
 BAL_T_LET, BAL_T_SHOW, BAL_T_IF, BAL_T_ELSE, BAL_T_WHILE, BAL_T_FOR, BAL_T_IN, BAL_T_FUNCTION, BAL_T_RETURN,
 BAL_T_PLUS, BAL_T_MINUS, BAL_T_STAR, BAL_T_SLASH, BAL_T_ASSIGN, BAL_T_EQUAL,
 BAL_T_NOT_EQUAL, BAL_T_GREATER, BAL_T_GREATER_EQUAL, BAL_T_LESS, BAL_T_LESS_EQUAL,
 BAL_T_LEFT_PAREN, BAL_T_RIGHT_PAREN, BAL_T_LEFT_BRACE, BAL_T_RIGHT_BRACE, BAL_T_COMMA, BAL_T_LEFT_BRACKET, BAL_T_RIGHT_BRACKET, BAL_T_RANGE, BAL_T_BREAK, BAL_T_CONTINUE, BAL_T_TRY, BAL_T_CATCH, BAL_T_IMPORT, BAL_T_CLASS, BAL_T_DOT, BAL_T_PUBLIC, BAL_T_PRIVATE, BAL_T_PROTECTED, BAL_T_STATIC, BAL_T_INTERFACE, BAL_T_ABSTRACT, BAL_T_IMPLEMENTS, BAL_T_ENUM, BAL_T_SWITCH, BAL_T_CASE, BAL_T_DEFAULT, BAL_T_COLON, BAL_T_ARROW
} BalTokenType;
typedef struct { BalTokenType type; const char *start; size_t length; int line; int column; } BalToken;
typedef struct { BalToken *items; size_t count; size_t capacity; } BalTokenList;
typedef struct { int line; int column; char message[160]; } BalLexError;
int bal_lex(const char *source, BalTokenList *tokens, BalLexError *error);
void bal_tokens_free(BalTokenList *tokens);
const char *bal_token_name(BalTokenType type);
#endif