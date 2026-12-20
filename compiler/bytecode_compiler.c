#include "bytecode_compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    BalToken names[BAL_BC_MAX_LOCALS];
    size_t count;
} LocalTable;

static int compile_error(BalBytecodeCompileError *error, const char *message) {
    if (error) snprintf(error->message, sizeof(error->message), "%s", message);
    return 0;
}

static int same_name(BalToken a, BalToken b) {
    return a.length == b.length && a.start && b.start &&
           memcmp(a.start, b.start, a.length) == 0;
}

static int find_local(const LocalTable *locals, BalToken name) {
    for (size_t i = 0; i < locals->count; ++i)
        if (same_name(locals->names[i], name)) return (int)i + 1;
    return -1;
}

static int add_local(LocalTable *locals, BalToken name) {
    if (find_local(locals, name) >= 0) return -1;
    if (locals->count >= BAL_BC_MAX_LOCALS) return -1;
    locals->names[locals->count] = name;
    return (int)++locals->count;
}

static int emit_expression(const BalAstNode *node, BalBytecode *program,
                           const LocalTable *locals, BalBytecodeCompileError *error) {
    if (!node) return compile_error(error, "missing expression node");

    if (node->kind == BAL_N_NUMBER) {
        char text[128], *end = NULL;
        if (!node->token.start || node->token.length == 0 || node->token.length >= sizeof(text))
            return compile_error(error, "numeric literal is too long or empty");
        memcpy(text, node->token.start, node->token.length);
        text[node->token.length] = '\0';
        double value = strtod(text, &end);
        if (end == text || *end != '\0') return compile_error(error, "invalid numeric literal");
        int constant = bal_bytecode_add_constant(program, value);
        if (constant < 0) return compile_error(error, "bytecode constant limit exceeded");
        if (!bal_bytecode_emit(program, BAL_BC_CONSTANT, constant))
            return compile_error(error, "bytecode instruction limit exceeded");
        return 1;
    }

    if (node->kind == BAL_N_IDENTIFIER) {
        int slot = find_local(locals, node->token);
        if (slot < 0) return compile_error(error, "unknown local variable");
        if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, slot))
            return compile_error(error, "bytecode instruction limit exceeded");
        return 1;
    }

    if (node->kind == BAL_N_UNARY) {
        if (!node->child || node->child->next)
            return compile_error(error, "malformed unary expression");
        if (!emit_expression(node->child, program, locals, error)) return 0;
        if (node->token.type == BAL_T_MINUS)
            return bal_bytecode_emit(program, BAL_BC_NEGATE, 0) ||
                   compile_error(error, "bytecode instruction limit exceeded");
        if (node->token.type == BAL_T_PLUS) return 1;
        return compile_error(error, "unsupported unary operator");
    }

    if (node->kind == BAL_N_BINARY) {
        const BalAstNode *left = node->child;
        const BalAstNode *right = left ? left->next : NULL;
        if (!left || !right || right->next) return compile_error(error, "malformed binary expression");
        if (!emit_expression(left, program, locals, error) ||
            !emit_expression(right, program, locals, error)) return 0;
        BalOpcode opcode;
        switch (node->token.type) {
            case BAL_T_PLUS: opcode = BAL_BC_ADD; break;
            case BAL_T_MINUS: opcode = BAL_BC_SUBTRACT; break;
            case BAL_T_STAR: opcode = BAL_BC_MULTIPLY; break;
            case BAL_T_SLASH: opcode = BAL_BC_DIVIDE; break;
            case BAL_T_EQUAL: opcode = BAL_BC_EQUAL; break;
            case BAL_T_NOT_EQUAL: opcode = BAL_BC_NOT_EQUAL; break;
            case BAL_T_LESS: opcode = BAL_BC_LESS; break;
            case BAL_T_LESS_EQUAL: opcode = BAL_BC_LESS_EQUAL; break;
            case BAL_T_GREATER: opcode = BAL_BC_GREATER; break;
            case BAL_T_GREATER_EQUAL: opcode = BAL_BC_GREATER_EQUAL; break;
            default: return compile_error(error, "unsupported binary operator");
        }
        return bal_bytecode_emit(program, opcode, 0) ||
               compile_error(error, "bytecode instruction limit exceeded");
    }
    return compile_error(error, "unsupported AST node in numeric expression");
}

static int finish_program(BalBytecode *program, BalBytecodeCompileError *error) {
    char verify_error[128];
    if (!bal_bytecode_emit(program, BAL_BC_RETURN, 0))
        return compile_error(error, "bytecode instruction limit exceeded");
    if (!bal_bytecode_verify(program, verify_error, sizeof(verify_error)))
        return compile_error(error, verify_error);
    return 1;
}

int bal_bytecode_compile_expression(const BalAstNode *expression,
                                    BalBytecode *program,
                                    BalBytecodeCompileError *error) {
    LocalTable locals = {0};
    if (error) error->message[0] = '\0';
    if (!expression || !program) return compile_error(error, "null expression or bytecode output");
    bal_bytecode_init(program);
    if (!emit_expression(expression, program, &locals, error)) return 0;
    return finish_program(program, error);
}

static int emit_statements(const BalAstNode *statement, BalBytecode *program,
                           LocalTable *locals, BalBytecodeCompileError *error) {
    for (; statement; statement=statement->next) {
        if(statement->kind==BAL_N_LET) {
            const BalAstNode *name=statement->child, *value=name?name->next:NULL;
            if(!name||name->kind!=BAL_N_IDENTIFIER||!value||value->next) return compile_error(error,"malformed variable declaration");
            int slot=add_local(locals,name->token);
            if(slot<0) return compile_error(error,"duplicate variable or local limit exceeded");
            if(!emit_expression(value,program,locals,error)||!bal_bytecode_emit(program,BAL_BC_STORE_LOCAL,slot))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if(statement->kind==BAL_N_ASSIGN) {
            const BalAstNode *value=statement->child; int slot=find_local(locals,statement->token);
            if(slot<0) return compile_error(error,"assignment to unknown local variable");
            if(!value||value->next) return compile_error(error,"malformed variable assignment");
            if(!emit_expression(value,program,locals,error)||!bal_bytecode_emit(program,BAL_BC_STORE_LOCAL,slot))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if(statement->kind==BAL_N_SHOW) {
            const BalAstNode *value=statement->child;
            if(!value||value->next) return compile_error(error,"malformed show statement");
            if(!emit_expression(value,program,locals,error)||!bal_bytecode_emit(program,BAL_BC_STORE_LOCAL,0))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if(statement->kind==BAL_N_IF) {
            const BalAstNode *condition=statement->child;
            const BalAstNode *then_block=condition?condition->next:NULL;
            const BalAstNode *else_block=then_block?then_block->next:NULL;
            if(!condition||!then_block||then_block->kind!=BAL_N_BLOCK||(else_block&&else_block->kind!=BAL_N_BLOCK)|| (else_block&&else_block->next))
                return compile_error(error,"malformed if statement");
            if(!emit_expression(condition,program,locals,error)) return 0;
            size_t false_jump=program->instruction_count;
            if(!bal_bytecode_emit(program,BAL_BC_JUMP_IF_FALSE,0)) return compile_error(error,"bytecode instruction limit exceeded");
            if(!emit_statements(then_block->child,program,locals,error)) return 0;
            if(else_block) {
                size_t end_jump=program->instruction_count;
                if(!bal_bytecode_emit(program,BAL_BC_JUMP,0)) return compile_error(error,"bytecode instruction limit exceeded");
                program->instructions[false_jump].operand=(int)program->instruction_count;
                if(!emit_statements(else_block->child,program,locals,error)) return 0;
                program->instructions[end_jump].operand=(int)program->instruction_count;
            } else program->instructions[false_jump].operand=(int)program->instruction_count;
        } else if(statement->kind==BAL_N_WHILE) {
            const BalAstNode *condition=statement->child;
            const BalAstNode *body=condition?condition->next:NULL;
            if(!condition||!body||body->kind!=BAL_N_BLOCK||body->next) return compile_error(error,"malformed while statement");
            size_t loop_start=program->instruction_count;
            if(!emit_expression(condition,program,locals,error)) return 0;
            size_t exit_jump=program->instruction_count;
            if(!bal_bytecode_emit(program,BAL_BC_JUMP_IF_FALSE,0)) return compile_error(error,"bytecode instruction limit exceeded");
            if(!emit_statements(body->child,program,locals,error)) return 0;
            if(!bal_bytecode_emit(program,BAL_BC_JUMP,(int)loop_start)) return compile_error(error,"bytecode instruction limit exceeded");
            program->instructions[exit_jump].operand=(int)program->instruction_count;
        } else return compile_error(error,"unsupported statement in bytecode program");
    }
    return 1;
}

int bal_bytecode_compile_program(const BalAstNode *root, BalBytecode *program,
                                 BalBytecodeCompileError *error) {
    LocalTable locals={0};
    int saw_show=0;
    if(error) error->message[0]='\0';
    if(!root||!program||(root->kind!=BAL_N_PROGRAM&&root->kind!=BAL_N_BLOCK))
        return compile_error(error,"expected a BAL program or block");
    bal_bytecode_init(program);
    /* Reserve local slot zero for the most recent show result. */
    locals.count=0;
    if(!emit_statements(root->child,program,&locals,error)) return 0;
    for(size_t i=0;i<program->instruction_count;i++)
        if(program->instructions[i].opcode==BAL_BC_STORE_LOCAL&&program->instructions[i].operand==0) saw_show=1;
    if(!saw_show) return compile_error(error,"program must contain at least one show statement");
    /* User locals use one-based slots; slot zero is the show result. */
    program->local_count=locals.count+1;
    if(!bal_bytecode_emit(program,BAL_BC_LOAD_LOCAL,0)) return compile_error(error,"bytecode instruction limit exceeded");
    return finish_program(program,error);
}
