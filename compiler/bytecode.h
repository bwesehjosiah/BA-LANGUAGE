#ifndef BAL_BYTECODE_H
#define BAL_BYTECODE_H

#include <stddef.h>

#define BAL_BC_MAX_INSTRUCTIONS 1024
#define BAL_BC_MAX_CONSTANTS 256
#define BAL_BC_MAX_STACK 256
#define BAL_BC_MAX_LOCALS 128
#define BAL_BC_MAX_FUNCTIONS 64
#define BAL_BC_MAX_FRAMES 64
#define BAL_BC_MAX_STEPS 1000000

typedef enum {
    BAL_BC_CONSTANT = 0,
    BAL_BC_ADD,
    BAL_BC_SUBTRACT,
    BAL_BC_MULTIPLY,
    BAL_BC_DIVIDE,
    BAL_BC_NEGATE,
    BAL_BC_LOAD_LOCAL,
    BAL_BC_STORE_LOCAL,
    BAL_BC_EQUAL,
    BAL_BC_NOT_EQUAL,
    BAL_BC_LESS,
    BAL_BC_LESS_EQUAL,
    BAL_BC_GREATER,
    BAL_BC_GREATER_EQUAL,
    BAL_BC_JUMP,
    BAL_BC_JUMP_IF_FALSE,
    BAL_BC_CALL,
    BAL_BC_RETURN
} BalOpcode;

typedef struct {
    BalOpcode opcode;
    int operand;
} BalInstruction;

typedef struct {
    size_t entry;
    size_t end;
    size_t local_count;
    size_t arity;
} BalBytecodeFunction;

typedef struct {
    BalInstruction instructions[BAL_BC_MAX_INSTRUCTIONS];
    size_t instruction_count;
    double constants[BAL_BC_MAX_CONSTANTS];
    size_t constant_count;
    size_t local_count;
    size_t main_end;
    BalBytecodeFunction functions[BAL_BC_MAX_FUNCTIONS];
    size_t function_count;
} BalBytecode;

typedef struct {
    double value;
    char error[128];
} BalVmResult;

void bal_bytecode_init(BalBytecode *program);
int bal_bytecode_add_constant(BalBytecode *program, double value);
int bal_bytecode_emit(BalBytecode *program, BalOpcode opcode, int operand);
int bal_bytecode_add_function(BalBytecode *program, size_t entry, size_t end,
                              size_t arity, size_t local_count);
int bal_bytecode_verify(const BalBytecode *program, char *error, size_t error_size);
int bal_vm_execute(const BalBytecode *program, BalVmResult *result);
const char *bal_opcode_name(BalOpcode opcode);

#endif
