#ifndef BAL_AST_RUNTIME_H
#define BAL_AST_RUNTIME_H
#include "parser.h"
void bal_runtime_init(void);
void bal_runtime_shutdown(void);
int bal_execute_ast_session(BalAstNode *root);
int bal_execute_ast(BalAstNode *root);
#endif
