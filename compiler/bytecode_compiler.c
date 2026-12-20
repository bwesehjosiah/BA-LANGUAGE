#include "bytecode_compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compile_error(BalBytecodeCompileError *error, const char *message) {
    if (error) snprintf(error->message, sizeof(error->message), "%s", message);
    return 0;
}

static int emit_expression(const BalAstNode *node, BalBytecode *program,
                           BalBytecodeCompileError *error) {
    if (!node) return compile_error(error, "missing expression node");

    if (node->kind == BAL_N_NUMBER) {
        char text[128];
        char *end = NULL;
        double value;
        if (!node->token.start || node->token.length == 0 ||
            node->token.length >= sizeof(text))
            return compile_error(error, "numeric literal is too long or empty");
        memcpy(text, node->token.start, node->token.length);
        text[node->token.length] = '\0';
        value = strtod(text, &end);
        if (end == text || *end != '\0')
            return compile_error(error, "invalid numeric literal");
        int constant = bal_bytecode_add_constant(program, value);
        if (constant < 0)
            return compile_error(error, "bytecode constant limit exceeded");
        if (!bal_bytecode_emit(program, BAL_BC_CONSTANT, constant))
            return compile_error(error, "bytecode instruction limit exceeded");
        return 1;
    }

    if (node->kind == BAL_N_UNARY) {
        if (!node->child || node->child->next)
            return compile_error(error, "malformed unary expression");
        if (!emit_expression(node->child, program, error)) return 0;
        if (node->token.type == BAL_T_MINUS) {
            if (!bal_bytecode_emit(program, BAL_BC_NEGATE, 0))
                return compile_error(error, "bytecode instruction limit exceeded");
            return 1;
        }
        if (node->token.type == BAL_T_PLUS) return 1;
        return compile_error(error, "unsupported unary operator");
    }

    if (node->kind == BAL_N_BINARY) {
        const BalAstNode *left = node->child;
        const BalAstNode *right = left ? left->next : NULL;
        if (!left || !right || right->next)
            return compile_error(error, "malformed binary expression");
        if (!emit_expression(left, program, error) ||
            !emit_expression(right, program, error)) return 0;

        BalOpcode opcode;
        switch (node->token.type) {
            case BAL_T_PLUS: opcode = BAL_BC_ADD; break;
            case BAL_T_MINUS: opcode = BAL_BC_SUBTRACT; break;
            case BAL_T_STAR: opcode = BAL_BC_MULTIPLY; break;
            case BAL_T_SLASH: opcode = BAL_BC_DIVIDE; break;
            default: return compile_error(error, "unsupported binary operator");
        }
        if (!bal_bytecode_emit(program, opcode, 0))
            return compile_error(error, "bytecode instruction limit exceeded");
        return 1;
    }

    return compile_error(error, "unsupported AST node in numeric expression");
}

int bal_bytecode_compile_expression(const BalAstNode *expression,
                                    BalBytecode *program,
                                    BalBytecodeCompileError *error) {
    char verify_error[128];
    if (error) error->message[0] = '\0';
    if (!expression || !program)
        return compile_error(error, "null expression or bytecode output");

    bal_bytecode_init(program);
    if (!emit_expression(expression, program, error)) return 0;
    if (!bal_bytecode_emit(program, BAL_BC_RETURN, 0))
        return compile_error(error, "bytecode instruction limit exceeded");
    if (!bal_bytecode_verify(program, verify_error, sizeof(verify_error)))
        return compile_error(error, verify_error);
    return 1;
}
