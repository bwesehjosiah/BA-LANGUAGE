#include "bytecode.h"

#include <stdio.h>
#include <string.h>

void bal_bytecode_init(BalBytecode *program) {
    if (program) memset(program, 0, sizeof(*program));
}

int bal_bytecode_add_constant(BalBytecode *program, double value) {
    if (!program || program->constant_count >= BAL_BC_MAX_CONSTANTS) return -1;
    program->constants[program->constant_count] = value;
    return (int)program->constant_count++;
}

int bal_bytecode_emit(BalBytecode *program, BalOpcode opcode, int operand) {
    if (!program || program->instruction_count >= BAL_BC_MAX_INSTRUCTIONS) return 0;
    if (opcode < BAL_BC_CONSTANT || opcode > BAL_BC_RETURN) return 0;
    program->instructions[program->instruction_count++] =
        (BalInstruction){opcode, operand};
    return 1;
}

const char *bal_opcode_name(BalOpcode opcode) {
    switch (opcode) {
        case BAL_BC_CONSTANT: return "CONSTANT";
        case BAL_BC_ADD: return "ADD";
        case BAL_BC_SUBTRACT: return "SUBTRACT";
        case BAL_BC_MULTIPLY: return "MULTIPLY";
        case BAL_BC_DIVIDE: return "DIVIDE";
        case BAL_BC_NEGATE: return "NEGATE";
        case BAL_BC_LOAD_LOCAL: return "LOAD_LOCAL";
        case BAL_BC_STORE_LOCAL: return "STORE_LOCAL";
        case BAL_BC_EQUAL: return "EQUAL";
        case BAL_BC_NOT_EQUAL: return "NOT_EQUAL";
        case BAL_BC_LESS: return "LESS";
        case BAL_BC_LESS_EQUAL: return "LESS_EQUAL";
        case BAL_BC_GREATER: return "GREATER";
        case BAL_BC_GREATER_EQUAL: return "GREATER_EQUAL";
        case BAL_BC_JUMP: return "JUMP";
        case BAL_BC_JUMP_IF_FALSE: return "JUMP_IF_FALSE";
        case BAL_BC_RETURN: return "RETURN";
        default: return "UNKNOWN";
    }
}

static int set_error(char *error, size_t error_size, const char *message) {
    if (error && error_size) snprintf(error, error_size, "%s", message);
    return 0;
}

int bal_bytecode_verify(const BalBytecode *program, char *error, size_t error_size) {
    int depth[BAL_BC_MAX_INSTRUCTIONS];
    size_t queue[BAL_BC_MAX_INSTRUCTIONS * 2];
    size_t head = 0, tail = 0;
    int saw_return = 0;
    if (error && error_size) error[0] = '\0';
    if (!program) return set_error(error, error_size, "null bytecode program");
    if (!program->instruction_count) return set_error(error, error_size, "empty bytecode program");
    if (program->instruction_count > BAL_BC_MAX_INSTRUCTIONS) return set_error(error, error_size, "instruction count exceeds limit");
    if (program->constant_count > BAL_BC_MAX_CONSTANTS) return set_error(error, error_size, "constant count exceeds limit");
    if (program->local_count > BAL_BC_MAX_LOCALS) return set_error(error, error_size, "local count exceeds limit");
    for (size_t i=0;i<BAL_BC_MAX_INSTRUCTIONS;i++) depth[i]=-1;
    depth[0]=0; queue[tail++]=0;
    while(head<tail) {
        size_t ip=queue[head++];
        BalInstruction in=program->instructions[ip];
        int d=depth[ip], next=d;
        int conditional=0, jump=0;
        if (in.opcode < BAL_BC_CONSTANT || in.opcode > BAL_BC_RETURN)
            return set_error(error,error_size,"invalid opcode");
        switch(in.opcode) {
            case BAL_BC_CONSTANT:
                if(in.operand<0||(size_t)in.operand>=program->constant_count) return set_error(error,error_size,"constant index out of range");
                next++; break;
            case BAL_BC_LOAD_LOCAL:
                if(in.operand<0||(size_t)in.operand>=program->local_count) return set_error(error,error_size,"local index out of range");
                next++; break;
            case BAL_BC_STORE_LOCAL:
                if(in.operand<0||(size_t)in.operand>=program->local_count) return set_error(error,error_size,"local index out of range");
                if(d<1) return set_error(error,error_size,"operand stack underflow");
                next--;
                break;
            case BAL_BC_NEGATE: if(d<1) return set_error(error,error_size,"operand stack underflow"); break;
            case BAL_BC_ADD: case BAL_BC_SUBTRACT: case BAL_BC_MULTIPLY: case BAL_BC_DIVIDE:
            case BAL_BC_EQUAL: case BAL_BC_NOT_EQUAL: case BAL_BC_LESS: case BAL_BC_LESS_EQUAL: case BAL_BC_GREATER: case BAL_BC_GREATER_EQUAL:
                if(d<2) return set_error(error,error_size,"operand stack underflow");
                next--;
                break;
            case BAL_BC_JUMP: jump=1; break;
            case BAL_BC_JUMP_IF_FALSE: if(d<1) return set_error(error,error_size,"operand stack underflow"); next--; conditional=1; break;
            case BAL_BC_RETURN:
                if(d!=1) return set_error(error,error_size,"RETURN requires exactly one stack value");
                saw_return=1; continue;
            default: return set_error(error,error_size,"invalid opcode");
        }
        if(next>BAL_BC_MAX_STACK) return set_error(error,error_size,"operand stack overflow");
        if(jump||conditional) {
            if(in.operand<0||(size_t)in.operand>=program->instruction_count) return set_error(error,error_size,"jump target out of range");
            size_t target=(size_t)in.operand;
            if(depth[target]<0) {depth[target]=next;if(tail>=sizeof(queue)/sizeof(queue[0])) return set_error(error,error_size,"control-flow graph too complex");queue[tail++]=target;}
            else if(depth[target]!=next) return set_error(error,error_size,"inconsistent stack depth at jump target");
        }
        if(!jump) {
            if(ip+1>=program->instruction_count) return set_error(error,error_size,"program path falls off end");
            if(depth[ip+1]<0) {depth[ip+1]=next;if(tail>=sizeof(queue)/sizeof(queue[0])) return set_error(error,error_size,"control-flow graph too complex");queue[tail++]=ip+1;}
            else if(depth[ip+1]!=next) return set_error(error,error_size,"inconsistent stack depth at instruction");
        }
    }
    return saw_return ? 1 : set_error(error,error_size,"program has no reachable RETURN");
}

int bal_vm_execute(const BalBytecode *program, BalVmResult *result) {
    double stack[BAL_BC_MAX_STACK];
    double locals[BAL_BC_MAX_LOCALS] = {0};
    size_t stack_count = 0;
    size_t steps = 0;

    if (result) {
        result->value = 0.0;
        result->error[0] = '\0';
    }
    if (!program || !result) return 0;
    if (!bal_bytecode_verify(program, result->error, sizeof(result->error))) return 0;

    for (size_t ip = 0; ip < program->instruction_count;) {
        if (++steps > BAL_BC_MAX_STEPS) {
            snprintf(result->error, sizeof(result->error), "%s", "execution step limit exceeded");
            return 0;
        }
        const BalInstruction instruction = program->instructions[ip];
        double right, left;

        switch (instruction.opcode) {
            case BAL_BC_CONSTANT:
                stack[stack_count++] = program->constants[instruction.operand];
                break;

            case BAL_BC_NEGATE:
                stack[stack_count - 1] = -stack[stack_count - 1];
                break;

            case BAL_BC_LOAD_LOCAL:
                stack[stack_count++] = locals[instruction.operand];
                break;

            case BAL_BC_STORE_LOCAL:
                locals[instruction.operand] = stack[--stack_count];
                break;

            case BAL_BC_ADD:
            case BAL_BC_SUBTRACT:
            case BAL_BC_MULTIPLY:
            case BAL_BC_DIVIDE:
                right = stack[--stack_count];
                left = stack[stack_count - 1];
                if (instruction.opcode == BAL_BC_ADD) stack[stack_count - 1] = left + right;
                else if (instruction.opcode == BAL_BC_SUBTRACT) stack[stack_count - 1] = left - right;
                else if (instruction.opcode == BAL_BC_MULTIPLY) stack[stack_count - 1] = left * right;
                else {
                    if (right == 0.0) {
                        snprintf(result->error, sizeof(result->error), "%s", "division by zero");
                        return 0;
                    }
                    stack[stack_count - 1] = left / right;
                }
                break;

            case BAL_BC_EQUAL: case BAL_BC_NOT_EQUAL: case BAL_BC_LESS:
            case BAL_BC_LESS_EQUAL: case BAL_BC_GREATER: case BAL_BC_GREATER_EQUAL:
                right=stack[--stack_count]; left=stack[stack_count-1];
                if(instruction.opcode==BAL_BC_EQUAL) stack[stack_count-1]=(left==right);
                else if(instruction.opcode==BAL_BC_NOT_EQUAL) stack[stack_count-1]=(left!=right);
                else if(instruction.opcode==BAL_BC_LESS) stack[stack_count-1]=(left<right);
                else if(instruction.opcode==BAL_BC_LESS_EQUAL) stack[stack_count-1]=(left<=right);
                else if(instruction.opcode==BAL_BC_GREATER) stack[stack_count-1]=(left>right);
                else stack[stack_count-1]=(left>=right);
                break;
            case BAL_BC_JUMP: ip=(size_t)instruction.operand; continue;
            case BAL_BC_JUMP_IF_FALSE:
                if(stack[--stack_count]==0.0) {ip=(size_t)instruction.operand;continue;}
                break;
            case BAL_BC_RETURN:
                result->value = stack[0];
                return 1;

            default:
                /* The verifier rejects this before execution. */
                snprintf(result->error, sizeof(result->error), "%s", "invalid opcode");
                return 0;
        }
        ip++;
    }

    snprintf(result->error, sizeof(result->error), "%s", "program ended without RETURN");
    return 0;
}
