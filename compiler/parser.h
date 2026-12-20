#ifndef BAL_PARSER_H
#define BAL_PARSER_H
#include "lexer.h"
typedef enum { BAL_N_PROGRAM, BAL_N_BLOCK, BAL_N_LET, BAL_N_ASSIGN, BAL_N_SHOW, BAL_N_IF, BAL_N_WHILE, BAL_N_FUNCTION, BAL_N_RETURN, BAL_N_BINARY, BAL_N_UNARY, BAL_N_NUMBER, BAL_N_STRING, BAL_N_IDENTIFIER, BAL_N_CALL, BAL_N_ARGUMENTS, BAL_N_PARAMETERS, BAL_N_ARRAY, BAL_N_INDEX, BAL_N_INDEX_ASSIGN, BAL_N_EXPRESSION, BAL_N_FOR, BAL_N_RANGE, BAL_N_BREAK, BAL_N_CONTINUE, BAL_N_TRY_CATCH, BAL_N_IMPORT, BAL_N_CLASS, BAL_N_MEMBER, BAL_N_MEMBER_ASSIGN, BAL_N_METHOD_CALL, BAL_N_INTERFACE, BAL_N_INTERFACES, BAL_N_ENUM, BAL_N_SWITCH, BAL_N_CASE, BAL_N_DEFAULT, BAL_N_REPEAT, BAL_N_REMEMBER } BalNodeKind;
typedef struct BalAstNode { BalNodeKind kind; BalToken token; int visibility; int is_static; int is_abstract; char declared_type[100]; char generic_parameters[8][32]; size_t generic_parameter_count; struct BalAstNode *child; struct BalAstNode *next; } BalAstNode;
typedef struct { int line; int column; char message[192]; } BalParseError;
int bal_parse(const BalTokenList *tokens, BalAstNode **root, BalParseError *error);
void bal_ast_free(BalAstNode *node);
#endif