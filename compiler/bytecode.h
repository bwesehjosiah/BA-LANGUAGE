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
#define BAL_BC_MAX_STRING 256
#define BAL_BC_MAX_ARRAYS 64
#define BAL_BC_MAX_ARRAY_ITEMS 64
#define BAL_BC_MAX_MAPS 32
#define BAL_BC_MAX_MAP_ITEMS 64
#define BAL_BC_MAX_OBJECTS 32
#define BAL_BC_MAX_OBJECT_PROPERTIES 64
#define BAL_BC_MAX_CLASSES 64
#define BAL_BC_MAX_FIELDS 128

typedef enum {
    BAL_BC_CONSTANT = 0,
    BAL_BC_STRING_CONSTANT,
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
    BAL_BC_RETURN,
    BAL_BC_ARRAY_NEW,
    BAL_BC_ARRAY_GET,
    BAL_BC_ARRAY_SET,
    BAL_BC_ARRAY_LENGTH,
    BAL_BC_MAP_NEW,
    BAL_BC_MAP_SET,
    BAL_BC_MAP_GET,
    BAL_BC_MAP_HAS_KEY,
    BAL_BC_MAP_KEYS,
    BAL_BC_POP,
    BAL_BC_DUP,
    BAL_BC_OBJECT_NEW,
    BAL_BC_OBJECT_SET,
    BAL_BC_OBJECT_GET,
    BAL_BC_OBJECT_HAS_PROPERTY,
    BAL_BC_OBJECT_SET_CLASS,
    BAL_BC_METHOD_CALL,
    BAL_BC_STATIC_METHOD_CALL,
    BAL_BC_CLASS_STATIC_OBJECT,
    BAL_BC_REPEAT_CHECK,
    BAL_BC_ARRAY_APPEND,
    BAL_BC_ARRAY_REMOVE,
    BAL_BC_RANGE_CHECK,
    BAL_BC_MAKE_CLOSURE,
    BAL_BC_CALL_CLOSURE,
    BAL_BC_TRY_BEGIN,
    BAL_BC_TRY_END,
    BAL_BC_PRINT,
    BAL_BC_ENUM_CONSTANT,
    BAL_BC_TYPE_OF,
    BAL_BC_CHECK_TYPE,
    BAL_BC_CALL_GENERIC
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
    int owner_class;
    int method_name_string;
    int is_method;
    int is_static;
    int is_private;
    int is_protected;
    int is_closure;
    int parameter_type_strings[BAL_BC_MAX_LOCALS];
    int return_type_string;
    int generic_parameter_strings[8];
    size_t generic_parameter_count;
} BalBytecodeFunction;

typedef struct { int owner_class; int name_string; int type_string; int is_static; int is_private; int is_protected; } BalBytecodeField;

typedef struct {
    BalInstruction instructions[BAL_BC_MAX_INSTRUCTIONS];
    size_t instruction_count;
    double constants[BAL_BC_MAX_CONSTANTS];
    char strings[BAL_BC_MAX_CONSTANTS][BAL_BC_MAX_STRING];
    size_t string_count;
    size_t constant_count;
    size_t local_count;
    size_t main_end;
    BalBytecodeFunction functions[BAL_BC_MAX_FUNCTIONS];
    size_t function_count;
    size_t class_count;
    int class_parents[BAL_BC_MAX_CLASSES];
    BalBytecodeField fields[BAL_BC_MAX_FIELDS];
    size_t field_count;
} BalBytecode;

typedef enum { BAL_VM_NUMBER, BAL_VM_STRING, BAL_VM_ARRAY, BAL_VM_MAP, BAL_VM_OBJECT, BAL_VM_CLOSURE, BAL_VM_ENUM } BalVmValueType;
typedef struct { BalVmValueType type; double number; int array_id; int map_id; int object_id; int closure_id; char string[BAL_BC_MAX_STRING]; } BalVmValue;
typedef struct { double value; BalVmValueType type; char string[BAL_BC_MAX_STRING]; char error[128]; size_t output_count; } BalVmResult;

void bal_bytecode_init(BalBytecode *program);
int bal_bytecode_add_constant(BalBytecode *program, double value);
int bal_bytecode_add_string(BalBytecode *program, const char *value);
int bal_bytecode_emit(BalBytecode *program, BalOpcode opcode, int operand);
int bal_bytecode_add_function(BalBytecode *program, size_t entry, size_t end,
                              size_t arity, size_t local_count);
int bal_bytecode_verify(const BalBytecode *program, char *error, size_t error_size);
int bal_vm_execute(const BalBytecode *program, BalVmResult *result);
const char *bal_opcode_name(BalOpcode opcode);

#endif
