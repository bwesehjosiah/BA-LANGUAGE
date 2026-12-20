#ifndef BAL_BYTECODE_COMPILER_H
#define BAL_BYTECODE_COMPILER_H

#include "bytecode.h"
#include "parser.h"

#include <stddef.h>

typedef struct {
    char message[160];
} BalBytecodeCompileError;

/* Compile one numeric expression AST into verified stack bytecode. */
int bal_bytecode_compile_expression(const BalAstNode *expression,
                                    BalBytecode *program,
                                    BalBytecodeCompileError *error);

/* Compile let/assignment/show statements with numeric local variables. */
int bal_bytecode_compile_program(const BalAstNode *root, BalBytecode *program,
                                 BalBytecodeCompileError *error);

#endif
