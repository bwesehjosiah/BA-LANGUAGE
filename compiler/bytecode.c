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
        case BAL_BC_RETURN: return "RETURN";
        default: return "UNKNOWN";
    }
}

static int set_error(char *error, size_t error_size, const char *message) {
    if (error && error_size) snprintf(error, error_size, "%s", message);
    return 0;
}

int bal_bytecode_verify(const BalBytecode *program, char *error, size_t error_size) {
    size_t stack_depth = 0;

    if (error && error_size) error[0] = '\0';
    if (!program) return set_error(error, error_size, "null bytecode program");
    if (program->instruction_count == 0)
        return set_error(error, error_size, "empty bytecode program");
    if (program->instruction_count > BAL_BC_MAX_INSTRUCTIONS)
        return set_error(error, error_size, "instruction count exceeds limit");
    if (program->constant_count > BAL_BC_MAX_CONSTANTS)
        return set_error(error, error_size, "constant count exceeds limit");
    if (program->local_count > BAL_BC_MAX_LOCALS)
        return set_error(error, error_size, "local count exceeds limit");

    for (size_t ip = 0; ip < program->instruction_count; ++ip) {
        const BalInstruction instruction = program->instructions[ip];

        switch (instruction.opcode) {
            case BAL_BC_CONSTANT:
                if (instruction.operand < 0 ||
                    (size_t)instruction.operand >= program->constant_count)
                    return set_error(error, error_size, "constant index out of range");
                stack_depth++;
                break;

            case BAL_BC_LOAD_LOCAL:
                if (instruction.operand < 0 || (size_t)instruction.operand >= program->local_count)
                    return set_error(error, error_size, "local index out of range");
                stack_depth++;
                break;

            case BAL_BC_STORE_LOCAL:
                if (instruction.operand < 0 || (size_t)instruction.operand >= program->local_count)
                    return set_error(error, error_size, "local index out of range");
                if (stack_depth < 1)
                    return set_error(error, error_size, "operand stack underflow");
                stack_depth--;
                break;

            case BAL_BC_NEGATE:
                if (stack_depth < 1)
                    return set_error(error, error_size, "operand stack underflow");
                break;

            case BAL_BC_ADD:
            case BAL_BC_SUBTRACT:
            case BAL_BC_MULTIPLY:
            case BAL_BC_DIVIDE:
                if (stack_depth < 2)
                    return set_error(error, error_size, "operand stack underflow");
                stack_depth--;
                break;

            case BAL_BC_RETURN:
                if (stack_depth != 1)
                    return set_error(error, error_size, "RETURN requires exactly one stack value");
                if (ip + 1 != program->instruction_count)
                    return set_error(error, error_size, "instructions found after RETURN");
                return 1;

            default:
                return set_error(error, error_size, "invalid opcode");
        }

        if (stack_depth > BAL_BC_MAX_STACK)
            return set_error(error, error_size, "operand stack overflow");
    }

    return set_error(error, error_size, "program ended without RETURN");
}

int bal_vm_execute(const BalBytecode *program, BalVmResult *result) {
    double stack[BAL_BC_MAX_STACK];
    double locals[BAL_BC_MAX_LOCALS] = {0};
    size_t stack_count = 0;

    if (result) {
        result->value = 0.0;
        result->error[0] = '\0';
    }
    if (!program || !result) return 0;
    if (!bal_bytecode_verify(program, result->error, sizeof(result->error))) return 0;

    for (size_t ip = 0; ip < program->instruction_count; ++ip) {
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

            case BAL_BC_RETURN:
                result->value = stack[0];
                return 1;

            default:
                /* The verifier rejects this before execution. */
                snprintf(result->error, sizeof(result->error), "%s", "invalid opcode");
                return 0;
        }
    }

    snprintf(result->error, sizeof(result->error), "%s", "program ended without RETURN");
    return 0;
}
