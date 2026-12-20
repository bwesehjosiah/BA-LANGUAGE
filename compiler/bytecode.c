#include "bytecode.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    BalVmValue items[BAL_BC_MAX_ARRAY_ITEMS];
    size_t count;
    char element_type[100];
} BalVmArray;

typedef struct { char key[BAL_BC_MAX_STRING]; BalVmValue value; } BalVmMapEntry;
typedef struct { BalVmMapEntry items[BAL_BC_MAX_MAP_ITEMS]; size_t count; char key_type[100]; char value_type[100]; } BalVmMap;
typedef struct { BalVmMapEntry properties[BAL_BC_MAX_OBJECT_PROPERTIES]; size_t count; int class_id; int is_class_storage; } BalVmObject;

typedef struct {
    size_t return_ip;
    size_t stack_base;
    size_t function_index;
    BalVmValue locals[BAL_BC_MAX_LOCALS];
    int closure_id;
    char generic_bindings[8][32];
} BalVmFrame;
typedef struct { size_t function_index; BalVmValue captured; } BalVmClosure;
typedef struct { size_t target, stack_count, frame_count; int local_slot; } BalVmHandler;

static void print_vm_value(const BalVmValue *value,
                           const BalVmArray *arrays, size_t array_count,
                           const BalVmMap *maps, size_t map_count,
                           const BalVmObject *objects, size_t object_count,
                           int depth) {
    if (!value || depth > 8) { printf("..."); return; }
    switch (value->type) {
        case BAL_VM_NUMBER: printf("%g", value->number); break;
        case BAL_VM_STRING: printf("%s", value->string); break;
        case BAL_VM_ENUM: printf("%s", value->string); break;
        case BAL_VM_ARRAY:
            if (value->array_id < 0 || (size_t)value->array_id >= array_count) { printf("[]"); break; }
            printf("[");
            for (size_t i = 0; i < arrays[value->array_id].count; ++i) {
                if (i) printf(", ");
                print_vm_value(&arrays[value->array_id].items[i], arrays, array_count,
                               maps, map_count, objects, object_count, depth + 1);
            }
            printf("]");
            break;
        case BAL_VM_MAP:
            if (value->map_id < 0 || (size_t)value->map_id >= map_count) { printf("{}"); break; }
            printf("{");
            for (size_t i = 0; i < maps[value->map_id].count; ++i) {
                if (i) printf(", ");
                printf("%s: ", maps[value->map_id].items[i].key);
                print_vm_value(&maps[value->map_id].items[i].value, arrays, array_count,
                               maps, map_count, objects, object_count, depth + 1);
            }
            printf("}");
            break;
        case BAL_VM_OBJECT:
            if (value->object_id < 0 || (size_t)value->object_id >= object_count) { printf("{}"); break; }
            printf("{");
            for (size_t i = 0; i < objects[value->object_id].count; ++i) {
                if (i) printf(", ");
                printf("%s: ", objects[value->object_id].properties[i].key);
                print_vm_value(&objects[value->object_id].properties[i].value, arrays, array_count,
                               maps, map_count, objects, object_count, depth + 1);
            }
            printf("}");
            break;
        case BAL_VM_CLOSURE: printf("<function>"); break;
    }
}

void bal_bytecode_init(BalBytecode *program) {
    if (program) memset(program, 0, sizeof(*program));
}

int bal_bytecode_add_constant(BalBytecode *program, double value) {
    if (!program || program->constant_count >= BAL_BC_MAX_CONSTANTS) return -1;
    program->constants[program->constant_count] = value;
    return (int)program->constant_count++;
}

int bal_bytecode_add_string(BalBytecode *program, const char *value) {
    if (!program || !value || program->string_count >= BAL_BC_MAX_CONSTANTS || strlen(value) >= BAL_BC_MAX_STRING) return -1;
    size_t index = program->string_count++;
    memcpy(program->strings[index], value, strlen(value) + 1);
    return (int)index;
}

int bal_bytecode_emit(BalBytecode *program, BalOpcode opcode, int operand) {
    if (!program || program->instruction_count >= BAL_BC_MAX_INSTRUCTIONS) return 0;
    if (opcode < BAL_BC_CONSTANT || opcode > BAL_BC_CALL_GENERIC) return 0;
    program->instructions[program->instruction_count++] = (BalInstruction){opcode, operand};
    return 1;
}

int bal_bytecode_add_function(BalBytecode *program, size_t entry, size_t end,
                              size_t arity, size_t local_count) {
    if (!program || program->function_count >= BAL_BC_MAX_FUNCTIONS ||
        arity > local_count || local_count > BAL_BC_MAX_LOCALS ||
        entry >= end || end > BAL_BC_MAX_INSTRUCTIONS) return -1;
    size_t index = program->function_count++;
    memset(&program->functions[index], 0, sizeof(program->functions[index]));
    program->functions[index].entry = entry;
    program->functions[index].end = end;
    program->functions[index].local_count = local_count;
    program->functions[index].arity = arity;
    program->functions[index].owner_class = -1;
    program->functions[index].method_name_string = -1;
    program->functions[index].return_type_string = -1;
    for (size_t i = 0; i < BAL_BC_MAX_LOCALS; ++i) program->functions[index].parameter_type_strings[i] = -1;
    for (size_t i = 0; i < 8; ++i) program->functions[index].generic_parameter_strings[i] = -1;
    return (int)index;
}

const char *bal_opcode_name(BalOpcode opcode) {
    switch (opcode) {
        case BAL_BC_CONSTANT: return "CONSTANT";
        case BAL_BC_STRING_CONSTANT: return "STRING_CONSTANT";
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
        case BAL_BC_CALL: return "CALL";
        case BAL_BC_RETURN: return "RETURN";
        case BAL_BC_ARRAY_NEW: return "ARRAY_NEW";
        case BAL_BC_ARRAY_GET: return "ARRAY_GET";
        case BAL_BC_ARRAY_SET: return "ARRAY_SET";
        case BAL_BC_ARRAY_LENGTH: return "ARRAY_LENGTH";
        case BAL_BC_MAP_NEW: return "MAP_NEW";
        case BAL_BC_MAP_SET: return "MAP_SET";
        case BAL_BC_MAP_GET: return "MAP_GET";
        case BAL_BC_MAP_HAS_KEY: return "MAP_HAS_KEY";
        case BAL_BC_MAP_KEYS: return "MAP_KEYS";
        case BAL_BC_POP: return "POP";
        case BAL_BC_DUP: return "DUP";
        case BAL_BC_OBJECT_NEW: return "OBJECT_NEW";
        case BAL_BC_OBJECT_SET: return "OBJECT_SET";
        case BAL_BC_OBJECT_GET: return "OBJECT_GET";
        case BAL_BC_OBJECT_HAS_PROPERTY: return "OBJECT_HAS_PROPERTY";
        case BAL_BC_OBJECT_SET_CLASS: return "OBJECT_SET_CLASS";
        case BAL_BC_METHOD_CALL: return "METHOD_CALL";
        case BAL_BC_STATIC_METHOD_CALL: return "STATIC_METHOD_CALL";
        case BAL_BC_CLASS_STATIC_OBJECT: return "CLASS_STATIC_OBJECT";
        case BAL_BC_REPEAT_CHECK: return "REPEAT_CHECK";
        case BAL_BC_ARRAY_APPEND: return "ARRAY_APPEND";
        case BAL_BC_ARRAY_REMOVE: return "ARRAY_REMOVE";
        case BAL_BC_RANGE_CHECK: return "RANGE_CHECK";
        case BAL_BC_MAKE_CLOSURE: return "MAKE_CLOSURE";
        case BAL_BC_CALL_CLOSURE: return "CALL_CLOSURE";
        case BAL_BC_TRY_BEGIN: return "TRY_BEGIN";
        case BAL_BC_TRY_END: return "TRY_END";
        case BAL_BC_PRINT: return "PRINT";
        case BAL_BC_ENUM_CONSTANT: return "ENUM_CONSTANT";
        case BAL_BC_TYPE_OF: return "TYPE_OF";
        case BAL_BC_CHECK_TYPE: return "CHECK_TYPE";
        case BAL_BC_CALL_GENERIC: return "CALL_GENERIC";
        default: return "UNKNOWN";
    }
}

static int set_error(char *error, size_t error_size, const char *message) {
    if (error && error_size) snprintf(error, error_size, "%s", message);
    return 0;
}

static int verify_region(const BalBytecode *program, size_t start, size_t end,
                         size_t local_count, char *error, size_t error_size) {
    int depth[BAL_BC_MAX_INSTRUCTIONS];
    size_t queue[BAL_BC_MAX_INSTRUCTIONS * 2];
    size_t head = 0, tail = 0;
    int saw_return = 0;
    if (start >= end || end > program->instruction_count)
        return set_error(error, error_size, "invalid bytecode region");
    for (size_t i = 0; i < BAL_BC_MAX_INSTRUCTIONS; ++i) depth[i] = -1;
    depth[start] = 0;
    queue[tail++] = start;

    while (head < tail) {
        size_t ip = queue[head++];
        BalInstruction in = program->instructions[ip];
        int next = depth[ip], conditional = 0, jump = 0;
        if (in.opcode < BAL_BC_CONSTANT || in.opcode > BAL_BC_CALL_GENERIC)
            return set_error(error, error_size, "invalid opcode");
        switch (in.opcode) {
            case BAL_BC_STRING_CONSTANT:
            case BAL_BC_ENUM_CONSTANT:
                if (in.operand < 0 || (size_t)in.operand >= program->string_count) return set_error(error, error_size, "string constant index out of range");
                next++;
                break;
            case BAL_BC_CHECK_TYPE:
                if (in.operand < 0 || (size_t)in.operand >= program->string_count || depth[ip] < 1)
                    return set_error(error, error_size, "invalid typed-value check");
                break;
            case BAL_BC_CONSTANT:
                if (in.operand < 0 || (size_t)in.operand >= program->constant_count)
                    return set_error(error, error_size, "constant index out of range");
                next++;
                break;
            case BAL_BC_LOAD_LOCAL:
                if (in.operand < 0 || (size_t)in.operand >= local_count)
                    return set_error(error, error_size, "local index out of range");
                next++;
                break;
            case BAL_BC_STORE_LOCAL:
                if (in.operand < 0 || (size_t)in.operand >= local_count)
                    return set_error(error, error_size, "local index out of range");
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_ARRAY_NEW:
                if (in.operand < 0 || in.operand > BAL_BC_MAX_ARRAY_ITEMS || depth[ip] < in.operand)
                    return set_error(error, error_size, "invalid array literal size or stack underflow");
                next = depth[ip] - in.operand + 1;
                break;
            case BAL_BC_ARRAY_GET:
            case BAL_BC_ARRAY_APPEND:
            case BAL_BC_ARRAY_REMOVE:
                if (depth[ip] < 2) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_ARRAY_SET:
                if (depth[ip] < 3) return set_error(error, error_size, "operand stack underflow");
                next -= 3;
                break;
            case BAL_BC_ARRAY_LENGTH:
            case BAL_BC_TYPE_OF:
            case BAL_BC_MAP_KEYS:
            case BAL_BC_REPEAT_CHECK:
            case BAL_BC_RANGE_CHECK:
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                break;
            case BAL_BC_PRINT:
            case BAL_BC_POP:
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_DUP:
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                next++;
                break;
            case BAL_BC_MAKE_CLOSURE:
                if (depth[ip] < 1 || in.operand < 0 || (size_t)in.operand >= program->function_count ||
                    !program->functions[in.operand].is_closure)
                    return set_error(error, error_size, "invalid closure creation");
                break;
            case BAL_BC_CALL_CLOSURE:
                if (in.operand < 0 || depth[ip] < in.operand + 1)
                    return set_error(error, error_size, "invalid closure call stack");
                next -= in.operand;
                break;
            case BAL_BC_OBJECT_NEW: case BAL_BC_CLASS_STATIC_OBJECT:
                if (in.opcode == BAL_BC_CLASS_STATIC_OBJECT && (in.operand < 0 || (size_t)in.operand >= program->class_count)) return set_error(error, error_size, "invalid static class object index");
                next++;
                break;
            case BAL_BC_OBJECT_SET_CLASS:
                if (depth[ip] < 1 || in.operand < 0 || (size_t)in.operand >= program->class_count) return set_error(error, error_size, "invalid object class assignment");
                break;
            case BAL_BC_METHOD_CALL: {
                int argc = in.operand & 255;
                int name_index = in.operand >> 8;
                if (in.operand < 0 || name_index < 0 || (size_t)name_index >= program->string_count || depth[ip] < argc + 1) return set_error(error, error_size, "invalid method call site");
                next -= argc;
                break;
            }
            case BAL_BC_STATIC_METHOD_CALL: {
                int argc = in.operand & 255;
                int name_index = (in.operand >> 8) & 255;
                int class_index = in.operand >> 16;
                if (in.operand < 0 || class_index < 0 || (size_t)class_index >= program->class_count ||
                    name_index < 0 || (size_t)name_index >= program->string_count || depth[ip] < argc)
                    return set_error(error, error_size, "invalid static method call site");
                next += 1 - argc;
                break;
            }
            case BAL_BC_OBJECT_SET:
                if (depth[ip] < 3) return set_error(error, error_size, "operand stack underflow");
                next -= 2;
                break;
            case BAL_BC_OBJECT_GET: case BAL_BC_OBJECT_HAS_PROPERTY:
                if (depth[ip] < 2) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_MAP_NEW:
                next++;
                break;
            case BAL_BC_MAP_SET:
                if (depth[ip] < 3) return set_error(error, error_size, "operand stack underflow");
                next -= 2;
                break;
            case BAL_BC_MAP_GET: case BAL_BC_MAP_HAS_KEY:
                if (depth[ip] < 2) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_NEGATE:
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                break;
            case BAL_BC_ADD: case BAL_BC_SUBTRACT: case BAL_BC_MULTIPLY: case BAL_BC_DIVIDE:
            case BAL_BC_EQUAL: case BAL_BC_NOT_EQUAL: case BAL_BC_LESS: case BAL_BC_LESS_EQUAL:
            case BAL_BC_GREATER: case BAL_BC_GREATER_EQUAL:
                if (depth[ip] < 2) return set_error(error, error_size, "operand stack underflow");
                next--;
                break;
            case BAL_BC_CALL: case BAL_BC_CALL_GENERIC: {
                size_t function_index = in.opcode == BAL_BC_CALL_GENERIC ? (size_t)(in.operand & 63) : (size_t)in.operand;
                if (in.operand < 0 || function_index >= program->function_count ||
                    (in.opcode == BAL_BC_CALL_GENERIC && ((size_t)(in.operand >> 6) >= program->string_count || program->functions[function_index].generic_parameter_count == 0)))
                    return set_error(error, error_size, "function or generic type argument index out of range");
                size_t arity = program->functions[function_index].arity;
                if ((size_t)depth[ip] < arity)
                    return set_error(error, error_size, "operand stack underflow");
                next += 1 - (int)arity;
                break;
            }
            case BAL_BC_TRY_BEGIN: {
                int target = in.operand >> 7;
                int slot = in.operand & 127;
                if (target < (int)start || (size_t)target >= end || slot >= (int)local_count)
                    return set_error(error, error_size, "invalid try/catch handler metadata");
                if (depth[target] < 0) {
                    depth[target] = next;
                    if (tail >= sizeof(queue) / sizeof(queue[0])) return set_error(error, error_size, "control-flow graph too complex");
                    queue[tail++] = (size_t)target;
                } else if (depth[target] != next) return set_error(error, error_size, "inconsistent stack depth at catch target");
                break;
            }
            case BAL_BC_TRY_END:
                break;
            case BAL_BC_JUMP:
                jump = 1;
                break;
            case BAL_BC_JUMP_IF_FALSE:
                if (depth[ip] < 1) return set_error(error, error_size, "operand stack underflow");
                next--;
                conditional = 1;
                break;
            case BAL_BC_RETURN:
                if (depth[ip] != 1)
                    return set_error(error, error_size, "RETURN requires exactly one stack value");
                saw_return = 1;
                continue;
            default:
                return set_error(error, error_size, "invalid opcode");
        }
        if (next > BAL_BC_MAX_STACK) return set_error(error, error_size, "operand stack overflow");
        if (jump || conditional) {
            if (in.operand < 0 || (size_t)in.operand < start || (size_t)in.operand >= end)
                return set_error(error, error_size, "jump target out of bytecode region");
            size_t target = (size_t)in.operand;
            if (depth[target] < 0) {
                depth[target] = next;
                if (tail >= sizeof(queue) / sizeof(queue[0]))
                    return set_error(error, error_size, "control-flow graph too complex");
                queue[tail++] = target;
            } else if (depth[target] != next) {
                return set_error(error, error_size, "inconsistent stack depth at jump target");
            }
        }
        if (!jump) {
            if (ip + 1 >= end) return set_error(error, error_size, "program path falls off end");
            if (depth[ip + 1] < 0) {
                depth[ip + 1] = next;
                if (tail >= sizeof(queue) / sizeof(queue[0]))
                    return set_error(error, error_size, "control-flow graph too complex");
                queue[tail++] = ip + 1;
            } else if (depth[ip + 1] != next) {
                return set_error(error, error_size, "inconsistent stack depth at instruction");
            }
        }
    }
    return saw_return ? 1 : set_error(error, error_size, "program has no reachable RETURN");
}

int bal_bytecode_verify(const BalBytecode *program, char *error, size_t error_size) {
    size_t main_end;
    if (error && error_size) error[0] = '\0';
    if (!program) return set_error(error, error_size, "null bytecode program");
    if (!program->instruction_count) return set_error(error, error_size, "empty bytecode program");
    if (program->instruction_count > BAL_BC_MAX_INSTRUCTIONS)
        return set_error(error, error_size, "instruction count exceeds limit");
    if (program->string_count > BAL_BC_MAX_CONSTANTS) return set_error(error, error_size, "string constant count exceeds limit");
    if (program->constant_count > BAL_BC_MAX_CONSTANTS)
        return set_error(error, error_size, "constant count exceeds limit");
    if (program->local_count > BAL_BC_MAX_LOCALS)
        return set_error(error, error_size, "local count exceeds limit");
    if (program->class_count > BAL_BC_MAX_CLASSES) return set_error(error, error_size, "class count exceeds limit");
    if (program->field_count > BAL_BC_MAX_FIELDS) return set_error(error, error_size, "field metadata count exceeds limit");
    for (size_t i = 0; i < program->field_count; ++i)
        if (program->fields[i].owner_class < 0 || (size_t)program->fields[i].owner_class >= program->class_count ||
            program->fields[i].name_string < 0 || (size_t)program->fields[i].name_string >= program->string_count ||
            (program->fields[i].type_string >= 0 && (size_t)program->fields[i].type_string >= program->string_count))
            return set_error(error, error_size, "invalid field metadata");
    if (program->function_count > BAL_BC_MAX_FUNCTIONS)
        return set_error(error, error_size, "function count exceeds limit");
    main_end = program->main_end ? program->main_end : program->instruction_count;
    if (main_end > program->instruction_count)
        return set_error(error, error_size, "main region out of range");
    if (!verify_region(program, 0, main_end, program->local_count, error, error_size)) return 0;
    size_t expected_entry = main_end;
    for (size_t i = 0; i < program->function_count; ++i) {
        const BalBytecodeFunction *fn = &program->functions[i];
        if (fn->is_method && (fn->owner_class < 0 || (size_t)fn->owner_class >= program->class_count || fn->method_name_string < 0 || (size_t)fn->method_name_string >= program->string_count)) return set_error(error, error_size, "invalid method metadata");
        if (fn->entry != expected_entry || fn->entry >= fn->end ||
            fn->end > program->instruction_count || fn->arity > fn->local_count ||
            fn->local_count > BAL_BC_MAX_LOCALS ||
            (fn->is_closure && (fn->is_method || fn->is_static || fn->arity != 0 || fn->local_count < 1)))
            return set_error(error, error_size, "invalid function metadata");
        if (fn->return_type_string >= 0 && (size_t)fn->return_type_string >= program->string_count)
            return set_error(error, error_size, "invalid function return type metadata");
        for (size_t pi = 0; pi < fn->arity; ++pi)
            if (fn->parameter_type_strings[pi] >= 0 && (size_t)fn->parameter_type_strings[pi] >= program->string_count)
                return set_error(error, error_size, "invalid function parameter type metadata");
        if (!verify_region(program, fn->entry, fn->end, fn->local_count, error, error_size)) return 0;
        expected_entry = fn->end;
    }
    if (program->function_count && expected_entry != program->instruction_count)
        return set_error(error, error_size, "unclaimed instructions after function regions");
    return 1;
}

static int class_is_same_or_child(const BalBytecode *program, int candidate, int owner) {
    int current = candidate;
    for (size_t depth = 0; depth < program->class_count && current >= 0 &&
         (size_t)current < program->class_count; ++depth) {
        if (current == owner) return 1;
        current = program->class_parents[current];
    }
    return 0;
}

static int field_declaring_class(const BalBytecode *program, int class_id, const char *name, int is_static) {
    int current = class_id;
    for (size_t depth = 0; depth < program->class_count && current >= 0 &&
         (size_t)current < program->class_count; ++depth) {
        for (size_t i = 0; i < program->field_count; ++i) {
            const BalBytecodeField *field = &program->fields[i];
            if (field->owner_class == current && field->is_static == is_static &&
                strcmp(program->strings[field->name_string], name) == 0) return current;
        }
        current = program->class_parents[current];
    }
    return class_id;
}

static int field_access_denied(const BalBytecode *program, int class_id, const char *name,
                               int caller_class, int is_static, int is_write) {
    int current = class_id;
    for (size_t depth = 0; depth < program->class_count && current >= 0 && (size_t)current < program->class_count; ++depth) {
        int next_class = program->class_parents[current];
        for (size_t i = 0; i < program->field_count; ++i) {
            const BalBytecodeField *field = &program->fields[i];
            if (field->owner_class == current && field->is_static == is_static &&
                strcmp(program->strings[field->name_string], name) == 0) {
                if (field->is_private && caller_class != field->owner_class) return 1;
                if (field->is_protected && !class_is_same_or_child(program, caller_class, field->owner_class)) return 2;
                return 0;
            }
        }
        current = next_class;
    }
    (void)is_write;
    return 0;
}

static int vm_collection_annotation(const char *expected, const char *kind,
                                    char *first, size_t first_size,
                                    char *second, size_t second_size) {
    size_t prefix = strlen(kind);
    if (strncmp(expected, kind, prefix) != 0 || expected[prefix] != '<') return 0;
    const char *comma = NULL;
    unsigned nesting = 0;
    for (const char *p = expected + prefix + 1; *p; ++p) {
        if (*p == '<') nesting++;
        else if (*p == '>') { if (nesting) nesting--; }
        else if (*p == ',' && nesting == 0) { comma = p; break; }
    }
    const char *end = strrchr(expected, '>');
    if (!end || end[1] != 0) return 0;
    const char *first_end = comma ? comma : end;
    size_t n = (size_t)(first_end - (expected + prefix + 1));
    if (!n || n >= first_size) return 0;
    memcpy(first, expected + prefix + 1, n); first[n] = 0;
    if (comma) {
        n = (size_t)(end - comma - 1);
        if (!n || n >= second_size) return 0;
        memcpy(second, comma + 1, n); second[n] = 0;
    }
    return comma ? 2 : 1;
}

static int vm_value_matches_type(const BalVmValue *value, const char *expected) {
    if (!value || !expected || !expected[0] || strcmp(expected, "any") == 0) return 1;
    int matches = (strcmp(expected, "number") == 0 && value->type == BAL_VM_NUMBER) ||
        (strcmp(expected, "string") == 0 && value->type == BAL_VM_STRING) ||
        (strcmp(expected, "array") == 0 && value->type == BAL_VM_ARRAY) ||
        (strcmp(expected, "map") == 0 && value->type == BAL_VM_MAP) ||
        (strcmp(expected, "object") == 0 && value->type == BAL_VM_OBJECT) ||
        (strcmp(expected, "enum") == 0 && value->type == BAL_VM_ENUM) ||
        (strcmp(expected, "function") == 0 && value->type == BAL_VM_CLOSURE);
    if (!matches && value->type == BAL_VM_ENUM) {
        size_t n = strlen(expected);
        matches = strncmp(value->string, expected, n) == 0 && value->string[n] == '.';
    }
    return matches;
}


static int vm_value_matches_collection_type(const BalVmValue *value, const char *expected,
                                            const BalVmArray *arrays, size_t array_count,
                                            const BalVmMap *maps, size_t map_count,
                                            unsigned depth);
static const char *vm_generic_value_type(const BalVmValue *value) {
    if (!value) return NULL;
    switch (value->type) {
        case BAL_VM_NUMBER: return "number";
        case BAL_VM_STRING: return "string";
        case BAL_VM_ARRAY: return "array";
        case BAL_VM_MAP: return "map";
        case BAL_VM_OBJECT: return "object";
        case BAL_VM_ENUM: return "enum";
        case BAL_VM_CLOSURE: return "function";
    }
    return NULL;
}

static int vm_infer_generic_type(const BalVmValue *value, const char *expected,
                                 const BalVmArray *arrays, size_t array_count,
                                 const BalVmMap *maps, size_t map_count,
                                 char bindings[8][32], unsigned depth) {
    if (!value || !expected || depth > 32) return 0;
    if (expected[0] == '$' && expected[1]) {
        size_t n=1; while ((expected[n]>='a'&&expected[n]<='z')||(expected[n]>='A'&&expected[n]<='Z')||(expected[n]>='0'&&expected[n]<='9')||expected[n]=='_') n++;
        char name[32]; if(n>=sizeof(name)) return 0; memcpy(name,expected+1,n-1); name[n-1]=0;
        size_t slot=8;
        /* Bindings are stored as name:type in each slot. */
        for(size_t i=0;i<8;i++) { char *sep=strchr(bindings[i],':'); if(sep && (size_t)(sep-bindings[i])==strlen(name) && strncmp(bindings[i],name,strlen(name))==0) {slot=i;break;} }
        if(slot==8) for(size_t i=0;i<8;i++) if(!bindings[i][0]) {slot=i;break;}
        if(slot==8) return 0;
        const char *actual=vm_generic_value_type(value); if(!actual) return 0;
        char *sep=strchr(bindings[slot],':');
        if(sep) return strcmp(sep+1,actual)==0;
        snprintf(bindings[slot],32,"%s:%s",name,actual); return 1;
    }
    if (strncmp(expected, "array<", 6) == 0) {
        size_t n=strlen(expected); if(n<8||expected[n-1]!='>'||value->type!=BAL_VM_ARRAY||value->array_id<0||(size_t)value->array_id>=array_count) return 0;
        char inner[100]; size_t len=n-7; if(!len||len>=sizeof(inner)) return 0; memcpy(inner,expected+6,len); inner[len]=0;
        const BalVmArray *array=&arrays[value->array_id];
        for(size_t i=0;i<array->count;i++) if(!vm_infer_generic_type(&array->items[i],inner,arrays,array_count,maps,map_count,bindings,depth+1)) return 0;
        return 1;
    }
    if (strncmp(expected, "map<", 4) == 0) {
        size_t n=strlen(expected); if(n<10||expected[n-1]!='>'||value->type!=BAL_VM_MAP||value->map_id<0||(size_t)value->map_id>=map_count) return 0;
        const char *comma=NULL; unsigned nesting=0;
        for(size_t i=4;i<n-1;i++) { if(expected[i]=='<') nesting++; else if(expected[i]=='>') { if(!nesting) return 0; nesting--; } else if(expected[i]==','&&nesting==0) { comma=expected+i; break; } }
        if(!comma) return 0;
        char key_type[100], value_type[100]; size_t kl=(size_t)(comma-(expected+4)), vl=(size_t)((expected+n-1)-(comma+1));
        if(!kl||kl>=sizeof(key_type)||!vl||vl>=sizeof(value_type)) return 0;
        memcpy(key_type,expected+4,kl); key_type[kl]=0; memcpy(value_type,comma+1,vl); value_type[vl]=0;
        BalVmMap *map=(BalVmMap *)&maps[value->map_id];
        for(size_t i=0;i<map->count;i++) {
            BalVmValue key={0}; key.type=BAL_VM_STRING; snprintf(key.string,sizeof(key.string),"%s",map->items[i].key);
            if(!vm_infer_generic_type(&key,key_type,arrays,array_count,maps,map_count,bindings,depth+1) ||
               !vm_infer_generic_type(&map->items[i].value,value_type,arrays,array_count,maps,map_count,bindings,depth+1)) return 0;
        }
        return 1;
    }
    return vm_value_matches_collection_type(value,expected,arrays,array_count,maps,map_count,depth);
}

static void vm_resolve_generic_type(const char *expected, char bindings[8][32], char *out, size_t capacity) {
    if(!expected||!out||!capacity) return;
    snprintf(out,capacity,"%s",expected);
    char result[100]; size_t w=0,n=strlen(expected);
    for(size_t i=0;i<n;) {
        if(expected[i]=='$') {
            size_t j=i+1; while((expected[j]>='a'&&expected[j]<='z')||(expected[j]>='A'&&expected[j]<='Z')||(expected[j]>='0'&&expected[j]<='9')||expected[j]=='_') j++;
            char name[32]; size_t nl=j-i-1; if(!nl||nl>=sizeof(name)) return; memcpy(name,expected+i+1,nl); name[nl]=0;
            const char *actual=NULL;
            for(size_t k=0;k<8;k++){char *sep=strchr(bindings[k],':');if(sep&&(size_t)(sep-bindings[k])==nl&&strncmp(bindings[k],name,nl)==0){actual=sep+1;break;}}
            if(!actual) { if(w+j-i>=sizeof(result)) return; memcpy(result+w,expected+i,j-i);w+=j-i; }
            else {size_t al=strlen(actual);if(w+al>=sizeof(result))return;memcpy(result+w,actual,al);w+=al;}
            i=j;
        } else {if(w+1>=sizeof(result))return;result[w++]=expected[i++];}
    }
    result[w]=0; snprintf(out,capacity,"%s",result);
}

static int vm_value_matches_collection_type(const BalVmValue *value, const char *expected,
                                            const BalVmArray *arrays, size_t array_count,
                                            const BalVmMap *maps, size_t map_count,
                                            unsigned depth) {
    if (depth > 32 || !value || !expected) return 0;
    if (strncmp(expected, "array<", 6) == 0) {
        size_t n = strlen(expected);
        if (n < 8 || expected[n - 1] != '>' || value->type != BAL_VM_ARRAY ||
            value->array_id < 0 || (size_t)value->array_id >= array_count) return 0;
        char inner[100]; size_t inner_len = n - 7;
        if (!inner_len || inner_len >= sizeof(inner)) return 0;
        memcpy(inner, expected + 6, inner_len); inner[inner_len] = 0;
        const BalVmArray *array = &arrays[value->array_id];
        for (size_t i = 0; i < array->count; ++i)
            if (!vm_value_matches_collection_type(&array->items[i], inner, arrays, array_count, maps, map_count, depth + 1)) return 0;
        return 1;
    }
    if (strncmp(expected, "map<", 4) == 0) {
        size_t n = strlen(expected);
        if (n < 10 || expected[n - 1] != '>' || value->type != BAL_VM_MAP ||
            value->map_id < 0 || (size_t)value->map_id >= map_count) return 0;
        const char *comma = NULL; unsigned nesting = 0;
        for (size_t i = 4; i < n - 1; ++i) {
            if (expected[i] == '<') nesting++;
            else if (expected[i] == '>') { if (!nesting) return 0; nesting--; }
            else if (expected[i] == ',' && nesting == 0) { comma = expected + i; break; }
        }
        if (!comma) return 0;
        char key_type[100], value_type[100];
        size_t key_len = (size_t)(comma - (expected + 4));
        size_t value_len = (size_t)((expected + n - 1) - (comma + 1));
        if (!key_len || key_len >= sizeof(key_type) || !value_len || value_len >= sizeof(value_type)) return 0;
        memcpy(key_type, expected + 4, key_len); key_type[key_len] = 0;
        memcpy(value_type, comma + 1, value_len); value_type[value_len] = 0;
        if (strcmp(key_type, "string") != 0) return 0;
        const BalVmMap *map = &maps[value->map_id];
        for (size_t i = 0; i < map->count; ++i)
            if (!vm_value_matches_collection_type(&map->items[i].value, value_type, arrays, array_count, maps, map_count, depth + 1)) return 0;
        return 1;
    }
    return vm_value_matches_type(value, expected);
}


static void vm_apply_collection_type(const BalVmValue *value, const char *expected,
                                     BalVmArray *arrays, size_t array_count,
                                     BalVmMap *maps, size_t map_count, unsigned depth) {
    if (!value || !expected || depth > 32) return;
    if (strncmp(expected, "array<", 6) == 0 && value->type == BAL_VM_ARRAY &&
        value->array_id >= 0 && (size_t)value->array_id < array_count) {
        size_t n = strlen(expected);
        if (n < 8 || expected[n - 1] != '>') return;
        char inner[100]; size_t len = n - 7;
        if (!len || len >= sizeof(inner)) return;
        memcpy(inner, expected + 6, len); inner[len] = 0;
        BalVmArray *array = &arrays[value->array_id];
        snprintf(array->element_type, sizeof(array->element_type), "%s", inner);
        for (size_t i = 0; i < array->count; ++i)
            vm_apply_collection_type(&array->items[i], inner, arrays, array_count, maps, map_count, depth + 1);
    } else if (strncmp(expected, "map<", 4) == 0 && value->type == BAL_VM_MAP &&
               value->map_id >= 0 && (size_t)value->map_id < map_count) {
        size_t n = strlen(expected); const char *comma = NULL; unsigned nesting = 0;
        if (n < 10 || expected[n - 1] != '>') return;
        for (size_t i = 4; i < n - 1; ++i) {
            if (expected[i] == '<') nesting++;
            else if (expected[i] == '>') { if (!nesting) return; nesting--; }
            else if (expected[i] == ',' && nesting == 0) { comma = expected + i; break; }
        }
        if (!comma) return;
        size_t key_len = (size_t)(comma - (expected + 4));
        size_t val_len = (size_t)((expected + n - 1) - (comma + 1));
        char key[100], val[100];
        if (!key_len || key_len >= sizeof(key) || !val_len || val_len >= sizeof(val)) return;
        memcpy(key, expected + 4, key_len); key[key_len] = 0;
        memcpy(val, comma + 1, val_len); val[val_len] = 0;
        BalVmMap *map = &maps[value->map_id];
        snprintf(map->key_type, sizeof(map->key_type), "%s", key);
        snprintf(map->value_type, sizeof(map->value_type), "%s", val);
        for (size_t i = 0; i < map->count; ++i)
            vm_apply_collection_type(&map->items[i].value, val, arrays, array_count, maps, map_count, depth + 1);
    }
}

int bal_vm_execute(const BalBytecode *program, BalVmResult *result) {
    BalVmValue stack[BAL_BC_MAX_STACK];
    BalVmFrame frames[BAL_BC_MAX_FRAMES];
    BalVmArray arrays[BAL_BC_MAX_ARRAYS];
    BalVmMap maps[BAL_BC_MAX_MAPS];
    BalVmObject objects[BAL_BC_MAX_OBJECTS];
    BalVmClosure closures[BAL_BC_MAX_FUNCTIONS];
    size_t array_count = 0, map_count = 0, object_count = program ? program->class_count : 0, closure_count = 0;
    size_t stack_count = 0, steps = 0, ip = 0, frame_count = 0;
    size_t main_locals = program ? program->local_count : 0;
    BalVmHandler handlers[BAL_BC_MAX_FRAMES];
    size_t handler_count = 0;

    if (result) {
        result->value = 0.0;
        result->type = BAL_VM_NUMBER;
        result->string[0] = '\0';
        result->error[0] = '\0';
    }
    if (!program || !result) return 0;
    if (!bal_bytecode_verify(program, result->error, sizeof(result->error))) return 0;
    memset(frames, 0, sizeof(frames));
    memset(arrays, 0, sizeof(arrays));
    memset(maps, 0, sizeof(maps));
    memset(objects, 0, sizeof(objects));
    memset(closures, 0, sizeof(closures));
    for (size_t oi = 0; oi < BAL_BC_MAX_OBJECTS; ++oi) objects[oi].class_id = -1;
    if (program && program->class_count > BAL_BC_MAX_OBJECTS) { snprintf(result->error, sizeof(result->error), "%s", "static class storage limit exceeded"); return 0; }
    for (size_t ci = 0; program && ci < program->class_count; ++ci) { objects[ci].class_id = (int)ci; objects[ci].is_class_storage = 1; }
    frames[0].function_index = (size_t)-1;
    frames[0].closure_id = -1;

    for (;;) {
        if (++steps > BAL_BC_MAX_STEPS) {
            snprintf(result->error, sizeof(result->error), "%s", "execution step limit exceeded");
            goto vm_raise;
        }
        if (ip >= program->instruction_count) {
            snprintf(result->error, sizeof(result->error), "%s", "instruction pointer out of range");
            goto vm_raise;
        }
        BalInstruction in = program->instructions[ip];
        BalVmValue *locals = frames[frame_count].locals;
        size_t local_count = frame_count == 0 ? main_locals :
            program->functions[frames[frame_count].function_index].local_count;
        switch (in.opcode) {
            case BAL_BC_REPEAT_CHECK:
            case BAL_BC_RANGE_CHECK:
                if (stack_count < 1 || stack[stack_count - 1].type != BAL_VM_NUMBER ||
                    !isfinite(stack[stack_count - 1].number) ||
                    floor(stack[stack_count - 1].number) != stack[stack_count - 1].number ||
                    (in.opcode == BAL_BC_REPEAT_CHECK &&
                     (stack[stack_count - 1].number < 0 || stack[stack_count - 1].number > 100000)) ||
                    (in.opcode == BAL_BC_RANGE_CHECK &&
                     (stack[stack_count - 1].number < -1000000000.0 || stack[stack_count - 1].number > 1000000000.0))) {
                    snprintf(result->error, sizeof(result->error), "%s",
                        in.opcode == BAL_BC_REPEAT_CHECK ?
                        "repeat count must be a whole number from 0 to 100000" :
                        "range endpoints must be whole numbers within the supported integer range");
                    goto vm_raise;
                }
                break;
            case BAL_BC_CONSTANT:
                stack[stack_count].type = BAL_VM_NUMBER;
                stack[stack_count].number = program->constants[in.operand];
                stack_count++;
                break;
            case BAL_BC_STRING_CONSTANT:
            case BAL_BC_ENUM_CONSTANT:
                stack[stack_count].type = in.opcode == BAL_BC_ENUM_CONSTANT ? BAL_VM_ENUM : BAL_VM_STRING;
                memcpy(stack[stack_count].string, program->strings[in.operand], BAL_BC_MAX_STRING);
                stack_count++;
                break;
            case BAL_BC_CHECK_TYPE: {
                if (!stack_count || in.operand < 0 || (size_t)in.operand >= program->string_count) {
                    snprintf(result->error, sizeof(result->error), "%s", "invalid typed-value check"); goto vm_raise;
                }
                const char *expected = program->strings[in.operand];
                BalVmValue *value = &stack[stack_count - 1];
                int matches = vm_value_matches_collection_type(value, expected, arrays, array_count, maps, map_count, 0);
                char first_type[100] = {0}, second_type[100] = {0};
                int collection_kind = vm_collection_annotation(expected, "array", first_type, sizeof(first_type), second_type, sizeof(second_type));
                if (collection_kind && value->type == BAL_VM_ARRAY && value->array_id >= 0 && (size_t)value->array_id < array_count && matches)
                    snprintf(arrays[value->array_id].element_type, sizeof(arrays[value->array_id].element_type), "%s", first_type);
                else {
                    collection_kind = vm_collection_annotation(expected, "map", first_type, sizeof(first_type), second_type, sizeof(second_type));
                    if (collection_kind == 2 && value->type == BAL_VM_MAP && value->map_id >= 0 && (size_t)value->map_id < map_count && matches) {
                        snprintf(maps[value->map_id].key_type, sizeof(maps[value->map_id].key_type), "%s", first_type);
                        snprintf(maps[value->map_id].value_type, sizeof(maps[value->map_id].value_type), "%s", second_type);
                    }
                }
                if (matches) vm_apply_collection_type(value, expected, arrays, array_count, maps, map_count, 0);
                if (!matches) {
                    const char *received = value->type == BAL_VM_NUMBER ? "number" :
                        value->type == BAL_VM_STRING ? "string" : value->type == BAL_VM_ARRAY ? "array" :
                        value->type == BAL_VM_MAP ? "map" : value->type == BAL_VM_OBJECT ? "object" :
                        value->type == BAL_VM_ENUM ? "enum" : value->type == BAL_VM_CLOSURE ? "function" : "unknown";
                    snprintf(result->error, sizeof(result->error),
                             "type error: value requires %s, received %s.", expected, received);
                    goto vm_raise;
                }
                break;
            }
            case BAL_BC_TYPE_OF: {
                if (!stack_count) { snprintf(result->error, sizeof(result->error), "%s", "type_of stack underflow"); goto vm_raise; }
                BalVmValue *value = &stack[stack_count - 1];
                const char *type = value->type == BAL_VM_NUMBER ? "number" :
                    value->type == BAL_VM_STRING ? "string" : value->type == BAL_VM_ENUM ? "enum" :
                    value->type == BAL_VM_ARRAY ? "array" : value->type == BAL_VM_MAP ? "map" :
                    value->type == BAL_VM_OBJECT ? "object" : value->type == BAL_VM_CLOSURE ? "function" : "unknown";
                value->type = BAL_VM_STRING;
                snprintf(value->string, sizeof(value->string), "%s", type);
                break;
            }
            case BAL_BC_ARRAY_NEW: {
                if (array_count >= BAL_BC_MAX_ARRAYS || in.operand < 0 ||
                    (size_t)in.operand > stack_count || in.operand > BAL_BC_MAX_ARRAY_ITEMS) {
                    snprintf(result->error, sizeof(result->error), "%s", "array storage limit exceeded");
                    goto vm_raise;
                }
                BalVmArray *array = &arrays[array_count];
                array->count = (size_t)in.operand;
                size_t base = stack_count - array->count;
                for (size_t i = 0; i < array->count; ++i) array->items[i] = stack[base + i];
                stack_count = base;
                stack[stack_count].type = BAL_VM_ARRAY;
                stack[stack_count].array_id = (int)array_count++;
                stack_count++;
                break;
            }
            case BAL_BC_PRINT: {
                if (!stack_count) { snprintf(result->error, sizeof(result->error), "%s", "PRINT stack underflow"); goto vm_raise; }
                BalVmValue value = stack[--stack_count];
                result->output_count++;
                result->type = value.type;
                if (value.type == BAL_VM_NUMBER) { result->value = value.number; printf("%g\n", value.number); }
                else if (value.type == BAL_VM_STRING || value.type == BAL_VM_ENUM) { memcpy(result->string, value.string, sizeof(result->string)); printf("%s\n", value.string); }
                else { print_vm_value(&value, arrays, array_count, maps, map_count,
                                      objects, object_count, 0); printf("\n"); }
                break;
            }
            case BAL_BC_POP:
                stack_count--;
                break;
            case BAL_BC_DUP:
                if (stack_count >= BAL_BC_MAX_STACK) { snprintf(result->error, sizeof(result->error), "%s", "operand stack overflow"); goto vm_raise; }
                stack[stack_count] = stack[stack_count - 1];
                stack_count++;
                break;
            case BAL_BC_CLASS_STATIC_OBJECT:
                if (in.operand < 0 || (size_t)in.operand >= program->class_count || stack_count >= BAL_BC_MAX_STACK) { snprintf(result->error, sizeof(result->error), "%s", "invalid static class object access"); goto vm_raise; }
                stack[stack_count].type = BAL_VM_OBJECT; stack[stack_count].object_id = in.operand; stack_count++;
                break;
            case BAL_BC_OBJECT_NEW:
                if (object_count >= BAL_BC_MAX_OBJECTS) { snprintf(result->error, sizeof(result->error), "%s", "object storage limit exceeded"); goto vm_raise; }
                memset(&objects[object_count], 0, sizeof(objects[object_count]));
                stack[stack_count].type = BAL_VM_OBJECT; stack[stack_count].object_id = (int)object_count++;
                stack_count++;
                break;
            case BAL_BC_OBJECT_SET_CLASS: {
                BalVmValue object = stack[stack_count - 1];
                if (object.type != BAL_VM_OBJECT || object.object_id < 0 || (size_t)object.object_id >= object_count || in.operand < 0 || (size_t)in.operand >= program->class_count) { snprintf(result->error, sizeof(result->error), "%s", "invalid class assignment to object"); goto vm_raise; }
                objects[object.object_id].class_id = in.operand;
                break;
            }
            case BAL_BC_METHOD_CALL: {
                size_t argc = (size_t)(in.operand & 255);
                size_t name_index = (size_t)(in.operand >> 8);
                size_t base = stack_count - argc - 1;
                BalVmValue receiver = stack[base];
                if (receiver.type != BAL_VM_OBJECT || receiver.object_id < 0 || (size_t)receiver.object_id >= object_count) { snprintf(result->error, sizeof(result->error), "%s", "instance method receiver must be an object"); goto vm_raise; }
                int class_id = objects[receiver.object_id].class_id;
                int method_index = -1;
                while (class_id >= 0) {
                    for (size_t fi = 0; fi < program->function_count; ++fi) {
                        const BalBytecodeFunction *candidate = &program->functions[fi];
                        if (candidate->is_method && !candidate->is_static && candidate->owner_class == class_id && strcmp(program->strings[candidate->method_name_string], program->strings[name_index]) == 0) { method_index = (int)fi; break; }
                    }
                    if (method_index >= 0) break;
                    class_id = program->class_parents[class_id];
                }
                if (method_index < 0) { snprintf(result->error, sizeof(result->error), "method '%s' not found for object's class", program->strings[name_index]); goto vm_raise; }
                const BalBytecodeFunction *fn = &program->functions[method_index];
                int caller_class = frame_count == 0 || frames[frame_count].function_index == (size_t)-1 ? -1 : program->functions[frames[frame_count].function_index].owner_class;
                if ((fn->is_private && caller_class != fn->owner_class) ||
                    (fn->is_protected && !class_is_same_or_child(program, caller_class, fn->owner_class))) {
                    snprintf(result->error, sizeof(result->error), "%s method access denied: '%s'", fn->is_private ? "private" : "protected", program->strings[name_index]); goto vm_raise;
                }
                if (fn->arity != argc + 1) { snprintf(result->error, sizeof(result->error), "method '%s' argument count mismatch", program->strings[name_index]); goto vm_raise; }
                char generic_binding[8][32] = {{0}};
                for (size_t ai = 0; ai < argc; ++ai) {
                    int ti = fn->parameter_type_strings[ai + 1];
                    if (ti >= 0 && ((size_t)ti >= program->string_count || !(strchr(program->strings[ti], '$') ? vm_infer_generic_type(&stack[base + ai + 1], program->strings[ti], arrays, array_count, maps, map_count, generic_binding, 0) : vm_value_matches_collection_type(&stack[base + ai + 1], program->strings[ti], arrays, array_count, maps, map_count, 0)))) {
                        char required_type[100] = "valid type"; if (ti >= 0 && (size_t)ti < program->string_count) vm_resolve_generic_type(program->strings[ti], generic_binding, required_type, sizeof(required_type));
                        snprintf(result->error, sizeof(result->error), "type error: parameter %zu of method '%s' requires %s.", ai + 1, program->strings[name_index], required_type); goto vm_raise;
                    }
                }
                for (size_t ai = 0; ai < argc; ++ai) {
                    int ti = fn->parameter_type_strings[ai + 1];
                    if (ti >= 0) { char resolved[100]; vm_resolve_generic_type(program->strings[ti], generic_binding, resolved, sizeof(resolved)); if (!strchr(resolved, '$')) vm_apply_collection_type(&stack[base + ai + 1], resolved, arrays, array_count, maps, map_count, 0); }
                }
                if (frame_count + 1 >= BAL_BC_MAX_FRAMES) { snprintf(result->error, sizeof(result->error), "%s", "call frame limit exceeded"); goto vm_raise; }
                BalVmFrame *callee = &frames[frame_count + 1]; memset(callee, 0, sizeof(*callee));
                callee->return_ip = ip + 1; callee->stack_base = base; callee->function_index = (size_t)method_index; callee->closure_id = -1;
                memcpy(callee->generic_bindings, generic_binding, sizeof(generic_binding));
                for (size_t ai = 0; ai < fn->arity; ++ai) callee->locals[ai] = stack[base + ai];
                stack_count = base; frame_count++; ip = fn->entry; continue;
            }
            case BAL_BC_STATIC_METHOD_CALL: {
                size_t argc = (size_t)(in.operand & 255);
                size_t name_index = (size_t)((in.operand >> 8) & 255);
                int class_id = in.operand >> 16;
                int method_index = -1;
                while (class_id >= 0) {
                    for (size_t fi = 0; fi < program->function_count; ++fi) {
                        const BalBytecodeFunction *candidate = &program->functions[fi];
                        if (candidate->is_method && candidate->is_static && candidate->owner_class == class_id &&
                            strcmp(program->strings[candidate->method_name_string], program->strings[name_index]) == 0) {
                            method_index = (int)fi; break;
                        }
                    }
                    if (method_index >= 0) break;
                    class_id = program->class_parents[class_id];
                }
                if (method_index < 0) { snprintf(result->error, sizeof(result->error), "static method '%s' not found", program->strings[name_index]); goto vm_raise; }
                const BalBytecodeFunction *fn = &program->functions[method_index];
                int caller_class = frame_count == 0 || frames[frame_count].function_index == (size_t)-1 ? -1 : program->functions[frames[frame_count].function_index].owner_class;
                if ((fn->is_private && caller_class != fn->owner_class) ||
                    (fn->is_protected && !class_is_same_or_child(program, caller_class, fn->owner_class))) {
                    snprintf(result->error, sizeof(result->error), "%s static method access denied: '%s'", fn->is_private ? "private" : "protected", program->strings[name_index]); goto vm_raise;
                }
                if (fn->arity != argc) { snprintf(result->error, sizeof(result->error), "static method '%s' argument count mismatch", program->strings[name_index]); goto vm_raise; }
                size_t arg_base = stack_count - argc;
                char generic_binding[8][32] = {{0}};
                for (size_t ai = 0; ai < argc; ++ai) {
                    int ti = fn->parameter_type_strings[ai];
                    if (ti >= 0 && ((size_t)ti >= program->string_count || !(strchr(program->strings[ti], '$') ? vm_infer_generic_type(&stack[arg_base + ai], program->strings[ti], arrays, array_count, maps, map_count, generic_binding, 0) : vm_value_matches_collection_type(&stack[arg_base + ai], program->strings[ti], arrays, array_count, maps, map_count, 0)))) {
                        char required_type[100] = "valid type"; if (ti >= 0 && (size_t)ti < program->string_count) vm_resolve_generic_type(program->strings[ti], generic_binding, required_type, sizeof(required_type));
                        snprintf(result->error, sizeof(result->error), "type error: parameter %zu of static method '%s' requires %s.", ai + 1, program->strings[name_index], required_type); goto vm_raise;
                    }
                }
                for (size_t ai = 0; ai < argc; ++ai) {
                    int ti = fn->parameter_type_strings[ai];
                    if (ti >= 0) { char resolved[100]; vm_resolve_generic_type(program->strings[ti], generic_binding, resolved, sizeof(resolved)); if (!strchr(resolved, '$')) vm_apply_collection_type(&stack[arg_base + ai], resolved, arrays, array_count, maps, map_count, 0); }
                }
                if (frame_count + 1 >= BAL_BC_MAX_FRAMES) { snprintf(result->error, sizeof(result->error), "%s", "call frame limit exceeded"); goto vm_raise; }
                size_t base = stack_count - argc;
                BalVmFrame *callee = &frames[frame_count + 1]; memset(callee, 0, sizeof(*callee));
                callee->return_ip = ip + 1; callee->stack_base = base; callee->function_index = (size_t)method_index; callee->closure_id = -1;
                memcpy(callee->generic_bindings, generic_binding, sizeof(generic_binding));
                for (size_t ai = 0; ai < argc; ++ai) callee->locals[ai] = stack[base + ai];
                stack_count = base; frame_count++; ip = fn->entry; continue;
            }
            case BAL_BC_OBJECT_SET: {
                BalVmValue value = stack[--stack_count]; BalVmValue key = stack[--stack_count]; BalVmValue object = stack[--stack_count];
                if (object.type != BAL_VM_OBJECT || object.object_id < 0 || (size_t)object.object_id >= object_count || key.type != BAL_VM_STRING) { snprintf(result->error, sizeof(result->error), "%s", "set_property() expects an object, string property name, and value"); goto vm_raise; }
                BalVmObject *instance = &objects[object.object_id]; size_t i;
                int caller_class = frame_count == 0 || frames[frame_count].function_index == (size_t)-1 ? -1 : program->functions[frames[frame_count].function_index].owner_class;
                for (i = 0; i < instance->count; ++i) if (strcmp(instance->properties[i].key, key.string) == 0) break;
                if (instance->is_class_storage) {
                    int owner = field_declaring_class(program, objects[object.object_id].class_id, key.string, 1);
                    instance = &objects[owner];
                    for (i = 0; i < instance->count; ++i) if (strcmp(instance->properties[i].key, key.string) == 0) break;
                }
                if (i < instance->count && instance->class_id >= 0) {
                    int denied = field_access_denied(program, object.object_id < (int)object_count ? objects[object.object_id].class_id : -1, key.string, caller_class, objects[object.object_id].is_class_storage, 1);
                    if (denied) { snprintf(result->error, sizeof(result->error), "%s property write denied: '%s'", denied == 1 ? "private" : "protected", key.string); goto vm_raise; }
                }
                if (instance->class_id >= 0) {
                    int field_owner = field_declaring_class(program, objects[object.object_id].class_id, key.string, objects[object.object_id].is_class_storage);
                    for (size_t fi = 0; fi < program->field_count; ++fi) {
                        const BalBytecodeField *field = &program->fields[fi];
                        if (field->owner_class == field_owner && field->is_static == objects[object.object_id].is_class_storage &&
                            strcmp(program->strings[field->name_string], key.string) == 0 && field->type_string >= 0 &&
                            !vm_value_matches_type(&value, program->strings[field->type_string])) {
                            snprintf(result->error, sizeof(result->error), "type error: field '%s' requires %s.", key.string, program->strings[field->type_string]); goto vm_raise;
                        }
                    }
                }
                if (i == instance->count) { if (instance->count >= BAL_BC_MAX_OBJECT_PROPERTIES) { snprintf(result->error, sizeof(result->error), "%s", "object property limit exceeded"); goto vm_raise; } snprintf(instance->properties[i].key, sizeof(instance->properties[i].key), "%s", key.string); instance->count++; }
                instance->properties[i].value = value; stack[stack_count].type = BAL_VM_NUMBER; stack[stack_count].number = 1.0; stack_count++;
                break;
            }
            case BAL_BC_OBJECT_GET: case BAL_BC_OBJECT_HAS_PROPERTY: {
                BalVmValue key = stack[--stack_count]; BalVmValue object = stack[--stack_count];
                if (object.type != BAL_VM_OBJECT || object.object_id < 0 || (size_t)object.object_id >= object_count || key.type != BAL_VM_STRING) { snprintf(result->error, sizeof(result->error), "%s", "object property lookup expects an object and string property name"); goto vm_raise; }
                BalVmObject *instance = &objects[object.object_id]; size_t i;
                int caller_class = frame_count == 0 || frames[frame_count].function_index == (size_t)-1 ? -1 : program->functions[frames[frame_count].function_index].owner_class;
                if (in.opcode == BAL_BC_OBJECT_GET && instance->class_id >= 0) {
                    int denied = field_access_denied(program, instance->class_id, key.string, caller_class, instance->is_class_storage, 0);
                    if (denied) { snprintf(result->error, sizeof(result->error), "%s %sproperty access denied: '%s'", denied == 1 ? "private" : "protected", instance->is_class_storage ? "static " : "", key.string); goto vm_raise; }
                }
                for (i = 0; i < instance->count; ++i) if (strcmp(instance->properties[i].key, key.string) == 0) break;
                if (instance->is_class_storage) {
                    int owner = field_declaring_class(program, objects[object.object_id].class_id, key.string, 1);
                    instance = &objects[owner];
                    for (i = 0; i < instance->count; ++i) if (strcmp(instance->properties[i].key, key.string) == 0) break;
                }
                if (in.opcode == BAL_BC_OBJECT_HAS_PROPERTY) { stack[stack_count].type = BAL_VM_NUMBER; stack[stack_count].number = (double)(i < instance->count); }
                else if (i == instance->count) { snprintf(result->error, sizeof(result->error), "property '%s' does not exist", key.string); goto vm_raise; }
                else stack[stack_count] = instance->properties[i].value;
                stack_count++;
                break;
            }
            case BAL_BC_MAP_NEW:
                if (map_count >= BAL_BC_MAX_MAPS) { snprintf(result->error, sizeof(result->error), "%s", "map storage limit exceeded"); goto vm_raise; }
                memset(&maps[map_count], 0, sizeof(maps[map_count]));
                stack[stack_count].type = BAL_VM_MAP; stack[stack_count].map_id = (int)map_count++;
                stack_count++;
                break;
            case BAL_BC_MAP_SET: {
                BalVmValue value = stack[--stack_count];
                BalVmValue key = stack[--stack_count];
                BalVmValue map_value = stack[--stack_count];
                if (map_value.type != BAL_VM_MAP || map_value.map_id < 0 || (size_t)map_value.map_id >= map_count || key.type != BAL_VM_STRING) {
                    snprintf(result->error, sizeof(result->error), "%s", "set() expects a map, string key, and value"); goto vm_raise;
                }
                BalVmMap *map = &maps[map_value.map_id]; size_t i;
                if (map->key_type[0] && !vm_value_matches_type(&key, map->key_type)) { snprintf(result->error, sizeof(result->error), "typed map requires %s keys", map->key_type); goto vm_raise; }
                if (map->value_type[0] && !vm_value_matches_collection_type(&value, map->value_type, arrays, array_count, maps, map_count, 0)) { snprintf(result->error, sizeof(result->error), "typed map requires %s values", map->value_type); goto vm_raise; }
                if (map->value_type[0]) vm_apply_collection_type(&value, map->value_type, arrays, array_count, maps, map_count, 0);
                for (i = 0; i < map->count; ++i) if (strcmp(map->items[i].key, key.string) == 0) break;
                if (i == map->count) {
                    if (map->count >= BAL_BC_MAX_MAP_ITEMS) { snprintf(result->error, sizeof(result->error), "%s", "map entry limit exceeded"); goto vm_raise; }
                    snprintf(map->items[i].key, sizeof(map->items[i].key), "%s", key.string); map->count++;
                }
                map->items[i].value = value;
                stack[stack_count].type = BAL_VM_NUMBER; stack[stack_count].number = 1.0; stack_count++;
                break;
            }
            case BAL_BC_MAP_GET: case BAL_BC_MAP_HAS_KEY: {
                BalVmValue key = stack[--stack_count]; BalVmValue map_value = stack[--stack_count];
                if (map_value.type != BAL_VM_MAP || map_value.map_id < 0 || (size_t)map_value.map_id >= map_count || key.type != BAL_VM_STRING) {
                    snprintf(result->error, sizeof(result->error), "%s", "map lookup expects a map and string key"); goto vm_raise;
                }
                BalVmMap *map = &maps[map_value.map_id]; size_t i;
                for (i = 0; i < map->count; ++i) if (strcmp(map->items[i].key, key.string) == 0) break;
                if (in.opcode == BAL_BC_MAP_HAS_KEY) { stack[stack_count].type = BAL_VM_NUMBER; stack[stack_count].number = (double)(i < map->count); }
                else if (i == map->count) { snprintf(result->error, sizeof(result->error), "get() key '%s' does not exist", key.string); goto vm_raise; }
                else stack[stack_count] = map->items[i].value;
                stack_count++;
                break;
            }
            case BAL_BC_MAP_KEYS: {
                BalVmValue map_value = stack[stack_count - 1];
                if (map_value.type != BAL_VM_MAP || map_value.map_id < 0 || (size_t)map_value.map_id >= map_count) { snprintf(result->error, sizeof(result->error), "%s", "keys() expects a valid map"); goto vm_raise; }
                if (array_count >= BAL_BC_MAX_ARRAYS || maps[map_value.map_id].count > BAL_BC_MAX_ARRAY_ITEMS) { snprintf(result->error, sizeof(result->error), "%s", "keys() array storage limit exceeded"); goto vm_raise; }
                BalVmArray *array = &arrays[array_count]; array->count = maps[map_value.map_id].count;
                for (size_t i = 0; i < array->count; ++i) { array->items[i].type = BAL_VM_STRING; snprintf(array->items[i].string, sizeof(array->items[i].string), "%s", maps[map_value.map_id].items[i].key); }
                stack[stack_count - 1].type = BAL_VM_ARRAY; stack[stack_count - 1].array_id = (int)array_count++;
                break;
            }
            case BAL_BC_ARRAY_APPEND:
            case BAL_BC_ARRAY_REMOVE: {
                BalVmValue value = stack[--stack_count];
                BalVmValue array_value = stack[--stack_count];
                if (array_value.type != BAL_VM_ARRAY || array_value.array_id < 0 ||
                    (size_t)array_value.array_id >= array_count) {
                    snprintf(result->error, sizeof(result->error), "%s", "array method requires a valid array");
                    goto vm_raise;
                }
                BalVmArray *array = &arrays[array_value.array_id];
                double answer = 0;
                if (in.opcode == BAL_BC_ARRAY_APPEND) {
                    if (array->element_type[0] && !vm_value_matches_collection_type(&value, array->element_type, arrays, array_count, maps, map_count, 0)) { snprintf(result->error, sizeof(result->error), "typed array requires %s elements", array->element_type); goto vm_raise; }
                    if (array->element_type[0]) vm_apply_collection_type(&value, array->element_type, arrays, array_count, maps, map_count, 0);
                    if (array->count >= BAL_BC_MAX_ARRAY_ITEMS) {
                        snprintf(result->error, sizeof(result->error), "%s", "array item limit exceeded");
                        goto vm_raise;
                    }
                    array->items[array->count++] = value;
                    answer = (double)array->count;
                } else {
                    for (size_t i = 0; i < array->count; ++i) {
                        BalVmValue item = array->items[i];
                        int equal = item.type == value.type &&
                            (item.type == BAL_VM_NUMBER ? item.number == value.number :
                             item.type == BAL_VM_STRING ? strcmp(item.string, value.string) == 0 :
                             item.type == BAL_VM_ARRAY ? item.array_id == value.array_id :
                             item.type == BAL_VM_MAP ? item.map_id == value.map_id :
                             item.object_id == value.object_id);
                        if (equal) {
                            for (size_t j = i + 1; j < array->count; ++j) array->items[j - 1] = array->items[j];
                            array->count--;
                            answer = 1;
                            break;
                        }
                    }
                }
                stack[stack_count].type = BAL_VM_NUMBER;
                stack[stack_count].number = answer;
                stack_count++;
                break;
            }
            case BAL_BC_ARRAY_GET: {
                BalVmValue index = stack[--stack_count];
                BalVmValue array_value = stack[--stack_count];
                if (array_value.type != BAL_VM_ARRAY || array_value.array_id < 0 ||
                    (size_t)array_value.array_id >= array_count || index.type != BAL_VM_NUMBER || !isfinite(index.number) ||
                    index.number < 0 || index.number >= (double)arrays[array_value.array_id].count ||
                    index.number != (double)(size_t)index.number) {
                    snprintf(result->error, sizeof(result->error), "%s", "array index is out of range or invalid");
                    goto vm_raise;
                }
                stack[stack_count++] = arrays[array_value.array_id].items[(size_t)index.number];
                break;
            }
            case BAL_BC_ARRAY_LENGTH: {
                BalVmValue array_value = stack[stack_count - 1];
                size_t length = 0;
                if (array_value.type == BAL_VM_ARRAY && array_value.array_id >= 0 &&
                    (size_t)array_value.array_id < array_count)
                    length = arrays[array_value.array_id].count;
                else if (array_value.type == BAL_VM_MAP && array_value.map_id >= 0 &&
                         (size_t)array_value.map_id < map_count)
                    length = maps[array_value.map_id].count;
                else {
                    snprintf(result->error, sizeof(result->error), "%s", "length() requires a valid array");
                    goto vm_raise;
                }
                stack[stack_count - 1].type = BAL_VM_NUMBER;
                stack[stack_count - 1].number = (double)length;
                break;
            }
            case BAL_BC_ARRAY_SET: {
                BalVmValue value = stack[--stack_count];
                BalVmValue index = stack[--stack_count];
                BalVmValue array_value = stack[--stack_count];
                if (array_value.type != BAL_VM_ARRAY || array_value.array_id < 0 ||
                    (size_t)array_value.array_id >= array_count || index.type != BAL_VM_NUMBER || !isfinite(index.number) ||
                    index.number < 0 || index.number >= (double)arrays[array_value.array_id].count ||
                    index.number != (double)(size_t)index.number) {
                    snprintf(result->error, sizeof(result->error), "%s", "array assignment index is out of range or invalid");
                    goto vm_raise;
                }
                BalVmArray *array = &arrays[array_value.array_id];
                if (array->element_type[0] && !vm_value_matches_collection_type(&value, array->element_type, arrays, array_count, maps, map_count, 0)) { snprintf(result->error, sizeof(result->error), "typed array requires %s elements", array->element_type); goto vm_raise; }
                if (array->element_type[0]) vm_apply_collection_type(&value, array->element_type, arrays, array_count, maps, map_count, 0);
                array->items[(size_t)index.number] = value;
                break;
            }
            case BAL_BC_NEGATE:
                if (stack[stack_count - 1].type != BAL_VM_NUMBER) { snprintf(result->error, sizeof(result->error), "%s", "unary minus requires a number"); goto vm_raise; }
                stack[stack_count - 1].number = -stack[stack_count - 1].number;
                break;
            case BAL_BC_LOAD_LOCAL:
                if ((size_t)in.operand >= local_count) {
                    snprintf(result->error, sizeof(result->error), "local index out of frame: %d", in.operand);
                    goto vm_raise;
                }
                stack[stack_count++] = locals[in.operand];
                break;
            case BAL_BC_STORE_LOCAL:
                if ((size_t)in.operand >= local_count) {
                    snprintf(result->error, sizeof(result->error), "local index out of frame: %d", in.operand);
                    goto vm_raise;
                }
                locals[in.operand] = stack[--stack_count];
                break;
            case BAL_BC_ADD: case BAL_BC_SUBTRACT: case BAL_BC_MULTIPLY: case BAL_BC_DIVIDE:
                { BalVmValue rhs = stack[--stack_count]; BalVmValue *lhs = &stack[stack_count - 1];
                if (in.opcode == BAL_BC_ADD && lhs->type == BAL_VM_STRING && rhs.type == BAL_VM_STRING) {
                    size_t a = strlen(lhs->string), b = strlen(rhs.string);
                    if (a + b >= BAL_BC_MAX_STRING) { snprintf(result->error, sizeof(result->error), "%s", "string concatenation exceeds length limit"); goto vm_raise; }
                    memcpy(lhs->string + a, rhs.string, b + 1);
                } else if (lhs->type != BAL_VM_NUMBER || rhs.type != BAL_VM_NUMBER) { snprintf(result->error, sizeof(result->error), "%s", "arithmetic requires numbers (or two strings with +)"); goto vm_raise; }
                else if (in.opcode == BAL_BC_ADD) lhs->number += rhs.number;
                else if (in.opcode == BAL_BC_SUBTRACT) lhs->number -= rhs.number;
                else if (in.opcode == BAL_BC_MULTIPLY) lhs->number *= rhs.number;
                else {
                    if (rhs.number == 0.0) {
                        snprintf(result->error, sizeof(result->error), "%s", "division by zero");
                        goto vm_raise;
                    }
                    lhs->number /= rhs.number;
                } }
                break;
            case BAL_BC_EQUAL: case BAL_BC_NOT_EQUAL: case BAL_BC_LESS:
            case BAL_BC_LESS_EQUAL: case BAL_BC_GREATER: case BAL_BC_GREATER_EQUAL:
                { BalVmValue rhs = stack[--stack_count]; BalVmValue *lhs = &stack[stack_count - 1]; int cmp;
                if ((lhs->type == BAL_VM_ENUM || rhs.type == BAL_VM_ENUM) &&
                    (in.opcode != BAL_BC_EQUAL && in.opcode != BAL_BC_NOT_EQUAL)) {
                    snprintf(result->error, sizeof(result->error), "%s", "only equality comparisons are supported for enum values"); goto vm_raise;
                }
                if ((lhs->type == BAL_VM_ENUM) != (rhs.type == BAL_VM_ENUM)) {
                    snprintf(result->error, sizeof(result->error), "%s", "cannot compare an enum value with a non-enum value"); goto vm_raise;
                }
                if (lhs->type != rhs.type) { if (in.opcode != BAL_BC_EQUAL && in.opcode != BAL_BC_NOT_EQUAL) { snprintf(result->error, sizeof(result->error), "%s", "ordering comparison requires numbers"); goto vm_raise; } cmp = 1; }
                else if (lhs->type == BAL_VM_STRING || lhs->type == BAL_VM_ENUM) cmp = strcmp(lhs->string, rhs.string);
                else if (lhs->type == BAL_VM_ARRAY) cmp = (lhs->array_id > rhs.array_id) - (lhs->array_id < rhs.array_id);
                else if (lhs->type == BAL_VM_MAP) cmp = (lhs->map_id > rhs.map_id) - (lhs->map_id < rhs.map_id);
                else if (lhs->type == BAL_VM_OBJECT) cmp = (lhs->object_id > rhs.object_id) - (lhs->object_id < rhs.object_id);
                else if (lhs->type == BAL_VM_CLOSURE) cmp = (lhs->closure_id > rhs.closure_id) - (lhs->closure_id < rhs.closure_id);
                else cmp = (lhs->number > rhs.number) - (lhs->number < rhs.number);
                int answer = in.opcode == BAL_BC_EQUAL ? cmp == 0 : in.opcode == BAL_BC_NOT_EQUAL ? cmp != 0 : in.opcode == BAL_BC_LESS ? cmp < 0 : in.opcode == BAL_BC_LESS_EQUAL ? cmp <= 0 : in.opcode == BAL_BC_GREATER ? cmp > 0 : cmp >= 0;
                lhs->type = BAL_VM_NUMBER; lhs->number = (double)answer; }
                break;
            case BAL_BC_JUMP:
                ip = (size_t)in.operand;
                continue;
            case BAL_BC_JUMP_IF_FALSE:
                { BalVmValue cond = stack[--stack_count]; int false_value = cond.type == BAL_VM_NUMBER ? cond.number == 0.0 : cond.type == BAL_VM_STRING ? cond.string[0] == '\0' : 0;
                if (false_value) {
                    ip = (size_t)in.operand;
                    continue;
                } }
                break;
            case BAL_BC_MAKE_CLOSURE: {
                if (closure_count >= BAL_BC_MAX_FUNCTIONS || stack_count >= BAL_BC_MAX_STACK) {
                    snprintf(result->error, sizeof(result->error), "%s", "closure storage limit exceeded"); goto vm_raise;
                }
                int id = (int)closure_count++;
                closures[id].function_index = (size_t)in.operand;
                closures[id].captured = stack[--stack_count];
                stack[stack_count].type = BAL_VM_CLOSURE;
                stack[stack_count].closure_id = id;
                stack_count++;
                break;
            }
            case BAL_BC_CALL_CLOSURE: {
                size_t argc = (size_t)in.operand;
                size_t base = stack_count - argc - 1;
                BalVmValue callable = stack[base];
                if (callable.type != BAL_VM_CLOSURE || callable.closure_id < 0 ||
                    (size_t)callable.closure_id >= closure_count) {
                    snprintf(result->error, sizeof(result->error), "%s", "attempted to call a non-closure value"); goto vm_raise;
                }
                BalVmClosure *closure = &closures[callable.closure_id];
                const BalBytecodeFunction *fn = &program->functions[closure->function_index];
                if (argc != 0) { snprintf(result->error, sizeof(result->error), "%s", "remembered functions expect no arguments"); goto vm_raise; }
                if (frame_count + 1 >= BAL_BC_MAX_FRAMES) { snprintf(result->error, sizeof(result->error), "%s", "call frame limit exceeded"); goto vm_raise; }
                BalVmFrame *callee = &frames[frame_count + 1]; memset(callee, 0, sizeof(*callee));
                callee->return_ip = ip + 1; callee->stack_base = base;
                callee->function_index = closure->function_index; callee->closure_id = callable.closure_id;
                callee->locals[0] = closure->captured;
                stack_count = base; frame_count++; ip = fn->entry; continue;
            }
            case BAL_BC_CALL: case BAL_BC_CALL_GENERIC: {
                size_t function_index = in.opcode == BAL_BC_CALL_GENERIC ? (size_t)(in.operand & 63) : (size_t)in.operand;
                const BalBytecodeFunction *fn = &program->functions[function_index];
                if (frame_count + 1 >= BAL_BC_MAX_FRAMES) {
                    snprintf(result->error, sizeof(result->error), "%s", "call frame limit exceeded");
                    goto vm_raise;
                }
                if (stack_count < fn->arity) {
                    snprintf(result->error, sizeof(result->error), "%s", "not enough call arguments");
                    goto vm_raise;
                }
                size_t base = stack_count - fn->arity;
                char generic_binding[8][32] = {{0}};
                if (in.opcode == BAL_BC_CALL_GENERIC) {
                    const char *types = program->strings[(size_t)in.operand >> 6];
                    size_t pos = 0;
                    for (size_t gi = 0; gi < fn->generic_parameter_count; ++gi) {
                        size_t end = pos; unsigned nesting = 0;
                        while (types[end]) { if (types[end] == '<') nesting++; else if (types[end] == '>') { if (!nesting) break; nesting--; } else if (types[end] == ',' && nesting == 0) break; end++; }
                        if (end == pos || end - pos >= 24 || (gi + 1 < fn->generic_parameter_count && types[end] != ',') || (gi + 1 == fn->generic_parameter_count && types[end] != 0)) {
                            snprintf(result->error, sizeof(result->error), "%s", "explicit generic type argument count or syntax mismatch"); goto vm_raise;
                        }
                        size_t name_index = (size_t)fn->generic_parameter_strings[gi];
                        if (name_index >= program->string_count || end - pos + strlen(program->strings[name_index]) + 2 > sizeof(generic_binding[gi])) { snprintf(result->error, sizeof(result->error), "%s", "invalid generic parameter metadata"); goto vm_raise; }
                        snprintf(generic_binding[gi], sizeof(generic_binding[gi]), "%s:%.*s", program->strings[name_index], (int)(end - pos), types + pos);
                        pos = types[end] == ',' ? end + 1 : end;
                    }
                }
                for (size_t ai = 0; ai < fn->arity; ++ai) {
                    int type_index = fn->parameter_type_strings[ai];
                    if (type_index >= 0 && ((size_t)type_index >= program->string_count ||
                        !(strchr(program->strings[type_index], '$') ? vm_infer_generic_type(&stack[base + ai], program->strings[type_index], arrays, array_count, maps, map_count, generic_binding, 0) : vm_value_matches_collection_type(&stack[base + ai], program->strings[type_index], arrays, array_count, maps, map_count, 0)))) {
                        char required_type[100] = "valid type";
                        if (type_index >= 0 && (size_t)type_index < program->string_count)
                            vm_resolve_generic_type(program->strings[type_index], generic_binding, required_type, sizeof(required_type));
                        snprintf(result->error, sizeof(result->error), "type error: parameter %zu of function requires %s.", ai + 1, required_type);
                        goto vm_raise;
                    }
                }
                for (size_t ai = 0; ai < fn->arity; ++ai) {
                    int type_index = fn->parameter_type_strings[ai];
                    if (type_index >= 0) { char resolved[100]; vm_resolve_generic_type(program->strings[type_index], generic_binding, resolved, sizeof(resolved)); if (!strchr(resolved, '$')) vm_apply_collection_type(&stack[base + ai], resolved, arrays, array_count, maps, map_count, 0); }
                }
                BalVmFrame *callee = &frames[frame_count + 1];
                memset(callee, 0, sizeof(*callee));
                callee->return_ip = ip + 1;
                callee->stack_base = base;
                callee->function_index = function_index;
                callee->closure_id = -1;
                memcpy(callee->generic_bindings, generic_binding, sizeof(generic_binding));
                for (size_t i = 0; i < fn->arity; ++i)
                    callee->locals[i] = stack[base + i];
                stack_count = base;
                frame_count++;
                ip = fn->entry;
                continue;
            }
            case BAL_BC_RETURN: {
                if (frame_count > 0) {
                    const BalBytecodeFunction *return_fn = &program->functions[frames[frame_count].function_index];
                    int ti = return_fn->return_type_string;
                    if (ti >= 0 && in.operand == 1) {
                        snprintf(result->error, sizeof(result->error), "type error: function is declared to return %s but did not return a value.",
                                 (size_t)ti < program->string_count ? program->strings[ti] : "a valid type"); goto vm_raise;
                    }
                    char resolved_return[100];
                    if (ti >= 0 && (size_t)ti >= program->string_count) { snprintf(result->error,sizeof(result->error),"invalid generic return metadata"); goto vm_raise; }
                    if (ti >= 0) vm_resolve_generic_type(program->strings[ti], frames[frame_count].generic_bindings, resolved_return, sizeof(resolved_return));
                    if (ti >= 0 && !(strchr(program->strings[ti], '$') ? vm_infer_generic_type(&stack[stack_count - 1], program->strings[ti], arrays, array_count, maps, map_count, frames[frame_count].generic_bindings, 0) : vm_value_matches_collection_type(&stack[stack_count - 1], program->strings[ti], arrays, array_count, maps, map_count, 0))) {
                        snprintf(result->error, sizeof(result->error), "type error: function return requires %s.", resolved_return); goto vm_raise;
                    }
                    if (ti >= 0) { vm_resolve_generic_type(program->strings[ti], frames[frame_count].generic_bindings, resolved_return, sizeof(resolved_return)); if (!strchr(resolved_return, '$')) vm_apply_collection_type(&stack[stack_count - 1], resolved_return, arrays, array_count, maps, map_count, 0); }
                }
                BalVmValue returned = stack[--stack_count];
                if (frame_count == 0) {
                    result->type = returned.type;
                    if (returned.type == BAL_VM_NUMBER) result->value = returned.number;
                    else if (returned.type == BAL_VM_STRING || returned.type == BAL_VM_ENUM) memcpy(result->string, returned.string, BAL_BC_MAX_STRING);
                    return 1;
                }
                size_t return_ip = frames[frame_count].return_ip;
                size_t base = frames[frame_count].stack_base;
                int closure_id = frames[frame_count].closure_id;
                if (closure_id >= 0 && (size_t)closure_id < closure_count)
                    closures[closure_id].captured = frames[frame_count].locals[0];
                frame_count--;
                stack_count = base;
                if (stack_count >= BAL_BC_MAX_STACK) {
                    snprintf(result->error, sizeof(result->error), "%s", "operand stack overflow");
                    goto vm_raise;
                }
                stack[stack_count++] = returned;
                ip = return_ip;
                continue;
            }
            case BAL_BC_TRY_BEGIN: {
                if (handler_count >= BAL_BC_MAX_FRAMES) { snprintf(result->error, sizeof(result->error), "%s", "try/catch nesting limit exceeded"); goto vm_raise; }
                BalVmHandler *handler = &handlers[handler_count++];
                handler->target = (size_t)(in.operand >> 7);
                handler->local_slot = in.operand & 127;
                handler->stack_count = stack_count;
                handler->frame_count = frame_count;
                break;
            }
            case BAL_BC_TRY_END:
                if (!handler_count) { snprintf(result->error, sizeof(result->error), "%s", "TRY_END without active handler"); goto vm_raise; }
                handler_count--;
                break;
            default:
                snprintf(result->error, sizeof(result->error), "%s", "invalid opcode");
                goto vm_raise;
        }
        ip++;
        continue;
vm_raise:
        if (handler_count) {
            BalVmHandler handler = handlers[--handler_count];
            while (frame_count > handler.frame_count) frame_count--;
            stack_count = handler.stack_count;
            BalVmValue caught = {0};
            caught.type = BAL_VM_STRING;
            snprintf(caught.string, sizeof(caught.string), "%s", result->error[0] ? result->error : "Runtime error");
            frames[handler.frame_count].locals[handler.local_slot] = caught;
            result->error[0] = '\0';
            ip = handler.target;
            continue;
        }
        return 0;
    }
}
