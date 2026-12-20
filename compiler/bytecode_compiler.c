#include "bytecode_compiler.h"

#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    BalToken names[BAL_BC_MAX_LOCALS];
    size_t count;
    size_t base;
    char declared_types[BAL_BC_MAX_LOCALS][100];
} LocalTable;

static const BalAstNode *compiled_functions[BAL_BC_MAX_FUNCTIONS];
static BalToken compiled_function_names[BAL_BC_MAX_FUNCTIONS];
static size_t compiled_function_arities[BAL_BC_MAX_FUNCTIONS];
static int compiled_function_is_method[BAL_BC_MAX_FUNCTIONS];
static int compiled_function_is_static[BAL_BC_MAX_FUNCTIONS];
static size_t compiled_function_owner[BAL_BC_MAX_FUNCTIONS];
static size_t compiling_function_index;
static size_t compiled_function_count;
static const BalAstNode *compiled_remembers[BAL_BC_MAX_FUNCTIONS];
static BalToken compiled_remember_names[BAL_BC_MAX_FUNCTIONS];
static size_t compiled_remember_count;
static int collect_remembers(const BalAstNode *node, size_t depth);
static int find_remember_function(const BalAstNode *node);
static const BalAstNode *compiled_classes[BAL_BC_MAX_FUNCTIONS];
static BalToken compiled_class_names[BAL_BC_MAX_FUNCTIONS];
static size_t compiled_class_count;
static const BalAstNode *compiled_program_root;
#define BAL_BC_MAX_ENUMS 64
static BalToken compiled_enum_names[BAL_BC_MAX_ENUMS];
static const BalAstNode *compiled_enum_nodes[BAL_BC_MAX_ENUMS];
static size_t compiled_enum_count;
static int same_name(BalToken a, BalToken b);
static int find_enum_index(BalToken name) { for (size_t i=0;i<compiled_enum_count;i++) if (same_name(compiled_enum_names[i],name)) return (int)i; return -1; }
static int compile_error(BalBytecodeCompileError *error, const char *message);
static int add_local(LocalTable *locals, BalToken name);
static int find_local(const LocalTable *locals, BalToken name);
static char repeat_local_names[BAL_BC_MAX_LOCALS][40];
static size_t repeat_local_name_count;
#define BAL_BC_MAX_LOOP_DEPTH 64
#define BAL_BC_MAX_LOOP_JUMPS 128
typedef struct {
    size_t start;
    size_t continue_target;
    size_t breaks[BAL_BC_MAX_LOOP_JUMPS];
    size_t break_count;
    size_t continues[BAL_BC_MAX_LOOP_JUMPS];
    size_t continue_count;
    int continue_target_known;
    int is_loop;
} BytecodeLoop;
static BytecodeLoop loop_stack[BAL_BC_MAX_LOOP_DEPTH];
static size_t loop_depth;
static size_t active_try_depth;

static int loop_push(size_t start, int target_known, size_t target,
                     BalBytecodeCompileError *error) {
    if (loop_depth >= BAL_BC_MAX_LOOP_DEPTH)
        return compile_error(error, "bytecode loop nesting limit exceeded");
    BytecodeLoop *loop = &loop_stack[loop_depth++];
    memset(loop, 0, sizeof(*loop));
    loop->start = start;
    loop->continue_target_known = target_known;
    loop->continue_target = target;
    loop->is_loop = 1;
    return 1;
}

static int switch_push(BalBytecodeCompileError *error) {
    if (loop_depth >= BAL_BC_MAX_LOOP_DEPTH)
        return compile_error(error, "switch nesting limit exceeded");
    BytecodeLoop *context = &loop_stack[loop_depth++];
    memset(context, 0, sizeof(*context));
    context->is_loop = 0;
    return 1;
}

static int loop_emit_break(BalBytecode *program, BalBytecodeCompileError *error) {
    if (!loop_depth) return compile_error(error, "break is only valid inside a loop or switch");
    BytecodeLoop *loop = &loop_stack[loop_depth - 1];
    if (loop->break_count >= BAL_BC_MAX_LOOP_JUMPS)
        return compile_error(error, "too many break statements in one loop");
    loop->breaks[loop->break_count] = program->instruction_count;
    loop->break_count++;
    return bal_bytecode_emit(program, BAL_BC_JUMP, 0) ||
           compile_error(error, "break instruction emission failed");
}

static int loop_emit_continue(BalBytecode *program, BalBytecodeCompileError *error) {
    size_t index = loop_depth;
    while (index > 0 && !loop_stack[index - 1].is_loop) index--;
    if (!index) return compile_error(error, "continue is only valid inside a loop");
    BytecodeLoop *loop = &loop_stack[index - 1];
    if (loop->continue_target_known)
        return bal_bytecode_emit(program, BAL_BC_JUMP, (int)loop->continue_target) ||
               compile_error(error, "continue instruction emission failed");
    if (loop->continue_count >= BAL_BC_MAX_LOOP_JUMPS)
        return compile_error(error, "too many continue statements in one loop");
    loop->continues[loop->continue_count] = program->instruction_count;
    loop->continue_count++;
    return bal_bytecode_emit(program, BAL_BC_JUMP, 0) ||
           compile_error(error, "continue instruction emission failed");
}

static void loop_pop_and_patch(BalBytecode *program, size_t continue_target,
                               size_t break_target) {
    BytecodeLoop loop = loop_stack[--loop_depth];
    for (size_t i = 0; i < loop.continue_count; ++i)
        program->instructions[loop.continues[i]].operand = (int)continue_target;
    for (size_t i = 0; i < loop.break_count; ++i)
        program->instructions[loop.breaks[i]].operand = (int)break_target;
}

static int add_temporary_local(LocalTable *locals, int *slot,
                               BalBytecodeCompileError *error) {
    while (repeat_local_name_count < BAL_BC_MAX_LOCALS) {
        char *name = repeat_local_names[repeat_local_name_count];
        snprintf(name, 40, "__bal_temp_%zu", repeat_local_name_count++);
        BalToken token = {.type=BAL_T_IDENTIFIER, .start=name, .length=strlen(name),
                          .line=0, .column=0};
        if (find_local(locals, token) >= 0) continue;
        *slot = add_local(locals, token);
        if (*slot >= 0) return 1;
    }
    return compile_error(error, "bytecode temporary local limit exceeded");
}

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
        if (same_name(locals->names[i], name)) return (int)i + (int)locals->base;
    return -1;
}

static int is_class_type_name(const char *type) {
    if (!type || !type[0]) return 0;
    size_t length = strlen(type);
    for (size_t i = 0; i < compiled_class_count; ++i)
        if (compiled_class_names[i].start && compiled_class_names[i].length == length &&
            memcmp(compiled_class_names[i].start, type, length) == 0) return 1;
    return 0;
}

static int add_local(LocalTable *locals, BalToken name) {
    if (find_local(locals, name) >= 0) return -1;
    if (locals->count + locals->base >= BAL_BC_MAX_LOCALS) return -1;
    locals->names[locals->count] = name;
    return (int)(++locals->count + locals->base - 1);
}

static const BalAstNode *class_parent_node(size_t index) {
    const BalAstNode *name = compiled_classes[index]->child;
    const BalAstNode *next = name ? name->next : NULL;
    return next && next->kind == BAL_N_IDENTIFIER ? next : NULL;
}

static const BalAstNode *class_interfaces_node(size_t index) {
    const BalAstNode *name = compiled_classes[index]->child;
    const BalAstNode *parent = class_parent_node(index);
    return parent ? parent->next : (name ? name->next : NULL);
}

static const BalAstNode *class_body_node(size_t index) {
    const BalAstNode *interfaces = class_interfaces_node(index);
    return interfaces ? interfaces->next : NULL;
}

static const BalAstNode *find_interface(BalToken name) {
    for (const BalAstNode *node = compiled_program_root ? compiled_program_root->child : NULL;
         node; node = node->next) {
        if (node->kind != BAL_N_INTERFACE) continue;
        const BalAstNode *interface_name = node->child;
        if (interface_name && interface_name->kind == BAL_N_IDENTIFIER &&
            same_name(interface_name->token, name)) return node;
    }
    return NULL;
}

static int find_class_index(BalToken name) {
    for (size_t i = 0; i < compiled_class_count; ++i)
        if (same_name(compiled_class_names[i], name)) return (int)i;
    return -1;
}

static int parent_class_index(size_t index) {
    const BalAstNode *parent = class_parent_node(index);
    if (!parent) return -1;
    if (parent->kind != BAL_N_IDENTIFIER) return -2;
    return find_class_index(parent->token);
}

static int find_method_in_class_chain(size_t class_index, BalToken name) {
    int current = (int)class_index;
    while (current >= 0) {
        for (size_t i = 0; i < compiled_function_count; ++i)
            if (compiled_function_is_method[i] && !compiled_function_is_static[i] && compiled_function_owner[i] == (size_t)current &&
                same_name(compiled_function_names[i], name)) return (int)i;
        current = parent_class_index((size_t)current);
    }
    return -1;
}

static int decode_string_token(BalToken token, char output[BAL_BC_MAX_STRING]) {
    if (!token.start || token.length < 2 || token.length - 2 >= BAL_BC_MAX_STRING) return 0;
    char quote = token.start[0];
    if (token.start[token.length - 1] != quote) return 0;
    size_t out = 0;
    for (size_t i = 1; i + 1 < token.length; ++i) {
        char ch = token.start[i];
        if (ch == '\\') {
            if (++i + 1 >= token.length) return 0;
            ch = token.start[i];
            if (ch == 'n') ch = '\n';
            else if (ch == 'r') ch = '\r';
            else if (ch == 't') ch = '\t';
            else if (ch != '\\' && ch != quote && ch != '"' && ch != '\'') return 0;
        }
        if (out + 1 >= BAL_BC_MAX_STRING) return 0;
        output[out++] = ch;
    }
    output[out] = '\0';
    return 1;
}

static int collect_remembers(const BalAstNode *node, size_t depth) {
    if (depth > 256) return 0;
    for (const BalAstNode *current = node; current; current = current->next) {
        if (current->kind == BAL_N_REMEMBER) {
            const BalAstNode *name = current->child;
            const BalAstNode *initial = name ? name->next : NULL;
            const BalAstNode *body = initial ? initial->next : NULL;
            if (!name || name->kind != BAL_N_IDENTIFIER || !initial || !body ||
                body->kind != BAL_N_BLOCK || body->next ||
                compiled_remember_count >= BAL_BC_MAX_FUNCTIONS) return 0;
            compiled_remembers[compiled_remember_count] = current;
            compiled_remember_names[compiled_remember_count++] = name->token;
        }
        if (current->child && !collect_remembers(current->child, depth + 1)) return 0;
    }
    return 1;
}

static int find_remember_function(const BalAstNode *node) {
    for (size_t i = 0; i < compiled_remember_count; ++i)
        if (compiled_remembers[i] == node) return (int)i;
    return -1;
}

static int emit_expression(const BalAstNode *node, BalBytecode *program,
                           const LocalTable *locals, BalBytecodeCompileError *error) {
    if (!node) return compile_error(error, "missing expression node");

    if (node->kind == BAL_N_REMEMBER) {
        const BalAstNode *name = node->child;
        const BalAstNode *initial = name ? name->next : NULL;
        const BalAstNode *body = initial ? initial->next : NULL;
        int remember_index = find_remember_function(node);
        if (remember_index < 0 || !name || !initial || !body || body->next)
            return compile_error(error, "malformed remembered function");
        int function_index = (int)(compiled_function_count + (size_t)remember_index);
        if (!emit_expression(initial, program, locals, error) ||
            !bal_bytecode_emit(program, BAL_BC_MAKE_CLOSURE, function_index))
            return error && error->message[0] ? 0 : compile_error(error, "remembered function creation failed");
        return 1;
    }

    if (node->kind == BAL_N_ARRAY) {
        size_t count = 0;
        for (const BalAstNode *item = node->child; item; item = item->next) {
            if (count >= BAL_BC_MAX_ARRAY_ITEMS)
                return compile_error(error, "bytecode array item limit exceeded");
            if (!emit_expression(item, program, locals, error)) return 0;
            count++;
        }
        return bal_bytecode_emit(program, BAL_BC_ARRAY_NEW, (int)count) ||
               compile_error(error, "bytecode instruction limit exceeded");
    }

    if (node->kind == BAL_N_MEMBER) {
        const BalAstNode *receiver = node->child;
        const BalAstNode *property = receiver ? receiver->next : NULL;
        if (!receiver || !property || property->kind != BAL_N_IDENTIFIER || property->next)
            return compile_error(error, "malformed object property access");
        int enum_index = receiver->kind == BAL_N_IDENTIFIER ? find_enum_index(receiver->token) : -1;
        if (enum_index >= 0) {
            const BalAstNode *enum_name = compiled_enum_nodes[enum_index]->child;
            const BalAstNode *members = enum_name ? enum_name->next : NULL;
            int found = 0;
            for (const BalAstNode *member = members ? members->child : NULL; member; member = member->next)
                if (same_name(member->token, property->token)) { found = 1; break; }
            if (!found) return compile_error(error, "unknown member in bytecode enum");
            char encoded[BAL_BC_MAX_STRING];
            if (!enum_name || enum_name->token.length + property->token.length + 2 >= sizeof(encoded)) return compile_error(error, "bytecode enum member name is too long");
            memcpy(encoded, enum_name->token.start, enum_name->token.length); encoded[enum_name->token.length]='.';
            memcpy(encoded+enum_name->token.length+1, property->token.start, property->token.length); encoded[enum_name->token.length+1+property->token.length]='\0';
            int constant = bal_bytecode_add_string(program, encoded);
            if (constant < 0 || !bal_bytecode_emit(program, BAL_BC_ENUM_CONSTANT, constant)) return compile_error(error, "bytecode enum constant emission failed");
            return 1;
        }
        int static_class = receiver->kind == BAL_N_IDENTIFIER ? find_class_index(receiver->token) : -1;
        char key[BAL_BC_MAX_STRING];
        if (!property->token.start || property->token.length == 0 || property->token.length >= sizeof(key))
            return compile_error(error, "invalid object property name");
        memcpy(key, property->token.start, property->token.length); key[property->token.length] = '\0';
        int constant = bal_bytecode_add_string(program, key);
        if (constant < 0 ||
            !(static_class >= 0 ? bal_bytecode_emit(program, BAL_BC_CLASS_STATIC_OBJECT, static_class) : emit_expression(receiver, program, locals, error)) ||
            !bal_bytecode_emit(program, BAL_BC_STRING_CONSTANT, constant) ||
            !bal_bytecode_emit(program, BAL_BC_OBJECT_GET, 0))
            return error && error->message[0] ? 0 : compile_error(error, "bytecode property access emission failed");
        return 1;
    }

    if (node->kind == BAL_N_INDEX) {
        const BalAstNode *array = node->child;
        const BalAstNode *index = array ? array->next : NULL;
        if (!array || !index || index->next)
            return compile_error(error, "malformed array index");
        if (!emit_expression(array, program, locals, error) ||
            !emit_expression(index, program, locals, error)) return 0;
        return bal_bytecode_emit(program, BAL_BC_ARRAY_GET, 0) ||
               compile_error(error, "bytecode instruction limit exceeded");
    }

    if (node->kind == BAL_N_STRING) {
        char decoded[BAL_BC_MAX_STRING];
        if (!decode_string_token(node->token, decoded)) return compile_error(error, "invalid or oversized string literal");
        int constant = bal_bytecode_add_string(program, decoded);
        if (constant < 0) return compile_error(error, "bytecode string constant limit exceeded");
        return bal_bytecode_emit(program, BAL_BC_STRING_CONSTANT, constant) ||
               compile_error(error, "bytecode instruction limit exceeded");
    }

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

    if (node->kind == BAL_N_METHOD_CALL) {
        const BalAstNode *receiver = node->child;
        const BalAstNode *method = receiver ? receiver->next : NULL;
        const BalAstNode *args = method ? method->next : NULL;
        if (!receiver || !method || method->kind != BAL_N_IDENTIFIER || !args ||
            args->kind != BAL_N_ARGUMENTS || args->next)
            return compile_error(error, "malformed instance method call");
        int static_class = receiver->kind == BAL_N_IDENTIFIER ? find_class_index(receiver->token) : -1;
        const BalAstNode *array_arg = args->child;
        int is_add = same_name(method->token, (BalToken){.start="add", .length=3}) ||
                     same_name(method->token, (BalToken){.start="append", .length=6});
        int is_remove = same_name(method->token, (BalToken){.start="remove", .length=6});
        int declared_method = 0;
        for (size_t fi = 0; fi < compiled_function_count; ++fi)
            if (compiled_function_is_method[fi] && same_name(compiled_function_names[fi], method->token)) {
                declared_method = 1;
                break;
            }
        if (static_class < 0 && !declared_method && (is_add || is_remove)) {
            if (!array_arg || array_arg->next)
                return compile_error(error, "array mutation methods expect exactly one value");
            if (!emit_expression(receiver, program, locals, error) ||
                !emit_expression(array_arg, program, locals, error) ||
                !bal_bytecode_emit(program, is_add ? BAL_BC_ARRAY_APPEND : BAL_BC_ARRAY_REMOVE, 0))
                return error && error->message[0] ? 0 : compile_error(error, "array method emission failed");
            return 1;
        }
        if (static_class >= 0) {
            size_t argc = 0;
            for (const BalAstNode *arg = args->child; arg; arg = arg->next) {
                if (!emit_expression(arg, program, locals, error)) return 0;
                argc++;
            }
            if (argc > 255 || method->token.length >= BAL_BC_MAX_STRING)
                return compile_error(error, "static method call argument or name limit exceeded");
            int name_index = bal_bytecode_add_string(program, "");
            if (name_index < 0 || name_index > 255) return compile_error(error, "static method name constant limit exceeded");
            memcpy(program->strings[name_index], method->token.start, method->token.length);
            program->strings[name_index][method->token.length] = '\0';
            return bal_bytecode_emit(program, BAL_BC_STATIC_METHOD_CALL,
                (static_class << 16) | (name_index << 8) | (int)argc) ||
                compile_error(error, "static method call emission failed");
        }
        int is_super = receiver->kind == BAL_N_IDENTIFIER && receiver->token.length == 5 &&
                       memcmp(receiver->token.start, "super", 5) == 0;
        int found = -1;
        if (is_super) {
            if (compiling_function_index >= compiled_function_count ||
                !compiled_function_is_method[compiling_function_index])
                return compile_error(error, "super is only valid inside a class method");
            int parent = parent_class_index(compiled_function_owner[compiling_function_index]);
            if (parent < 0) return compile_error(error, "super requires a declared parent class");
            found = find_method_in_class_chain((size_t)parent, method->token);
        } else {
            /* Ordinary calls are dynamically dispatched using the receiver's runtime class. */
            found = 0;
        }
        if (is_super && found < 0) return compile_error(error, "parent class has no matching instance method");
        size_t fn_index = is_super ? (size_t)found : 0;
        size_t argc = 1;
        if (is_super) {
            int this_slot = find_local(locals, (BalToken){.start="this", .length=4});
            if (this_slot < 0 || !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, this_slot))
                return compile_error(error, "super receiver is unavailable");
        } else if (!emit_expression(receiver, program, locals, error)) return 0;
        for (const BalAstNode *arg = args->child; arg; arg = arg->next) {
            if (!emit_expression(arg, program, locals, error)) return 0;
            argc++;
        }
        if (is_super) {
            if (compiled_function_arities[fn_index] != argc) return compile_error(error, "instance method argument count mismatch");
            return bal_bytecode_emit(program, BAL_BC_CALL, (int)fn_index) || compile_error(error, "method call emission failed");
        }
        if (argc > 255) return compile_error(error, "method call argument limit exceeded");
        int method_name = bal_bytecode_add_string(program, "");
        if (method_name < 0 || method->token.length >= BAL_BC_MAX_STRING) return compile_error(error, "method name is too long");
        memcpy(program->strings[method_name], method->token.start, method->token.length);
        program->strings[method_name][method->token.length] = '\0';
        return bal_bytecode_emit(program, BAL_BC_METHOD_CALL, (method_name << 8) | (int)(argc - 1)) || compile_error(error, "method call emission failed");
    }

    if (node->kind == BAL_N_CALL) {
        const BalAstNode *callee = node->child;
        const BalAstNode *args = callee ? callee->next : NULL;
        if (!callee || callee->kind != BAL_N_IDENTIFIER || !args ||
            args->kind != BAL_N_ARGUMENTS || args->next)
            return compile_error(error, "unsupported or malformed function call");
        const char *builtin = callee->token.start;
        size_t builtin_len = callee->token.length;
        size_t argc = 0; for (const BalAstNode *a = args->child; a; a = a->next) argc++;
        size_t class_index = compiled_class_count;
        for (size_t i = 0; i < compiled_class_count; ++i)
            if (same_name(compiled_class_names[i], callee->token)) { class_index = i; break; }
        if (class_index < compiled_class_count) {
            const BalAstNode *interfaces = class_interfaces_node(class_index);
            const BalAstNode *body = class_body_node(class_index);
            if (!interfaces || interfaces->kind != BAL_N_INTERFACES ||
                !body || body->kind != BAL_N_BLOCK || body->next)
                return compile_error(error, "malformed bytecode class declaration");
            if (!bal_bytecode_emit(program, BAL_BC_OBJECT_NEW, 0) ||
                !bal_bytecode_emit(program, BAL_BC_OBJECT_SET_CLASS, (int)class_index))
                return compile_error(error, "bytecode instruction limit exceeded");
            size_t argc = 0; for (const BalAstNode *a = args->child; a; a = a->next) argc++;
            const BalAstNode *initializer = NULL;
            int constructor_class = (int)class_index;
            while (constructor_class >= 0 && !initializer) {
                const BalAstNode *constructor_body = class_body_node((size_t)constructor_class);
                int declares_constructor = 0;
                for (const BalAstNode *member = constructor_body ? constructor_body->child : NULL; member; member = member->next) {
                    if (member->kind != BAL_N_FUNCTION || !member->child ||
                        member->child->token.length != 4 || memcmp(member->child->token.start, "init", 4) != 0) continue;
                    declares_constructor = 1;
                    for (size_t fi = 0; fi < compiled_function_count; ++fi)
                        if (compiled_functions[fi] == member && compiled_function_arities[fi] == argc + 1) {
                            initializer = member; break;
                        }
                    if (initializer) break;
                }
                if (!initializer && declares_constructor)
                    return compile_error(error, "no matching constructor overload for supplied arguments");
                if (!initializer) constructor_class = parent_class_index((size_t)constructor_class);
            }
            size_t class_chain[BAL_BC_MAX_FUNCTIONS], chain_count = 0;
            int chain_class = (int)class_index;
            while (chain_class >= 0 && chain_count < BAL_BC_MAX_FUNCTIONS) {
                class_chain[chain_count++] = (size_t)chain_class;
                chain_class = parent_class_index((size_t)chain_class);
            }
            while (chain_count > 0) {
                const BalAstNode *field_body = class_body_node(class_chain[--chain_count]);
                for (const BalAstNode *field = field_body ? field_body->child : NULL; field; field = field->next) {
                if (field->kind != BAL_N_LET || field->is_static) continue;
                const BalAstNode *field_name = field->child;
                const BalAstNode *initial = field_name ? field_name->next : NULL;
                if (!field_name || field_name->kind != BAL_N_IDENTIFIER || !initial || initial->next ||
                    (initial->kind != BAL_N_NUMBER && initial->kind != BAL_N_STRING))
                    return compile_error(error, "bytecode class fields require number or string literal defaults");
                char key[BAL_BC_MAX_STRING];
                if (!field_name->token.start || field_name->token.length == 0 || field_name->token.length >= sizeof(key))
                    return compile_error(error, "invalid class field name");
                memcpy(key, field_name->token.start, field_name->token.length); key[field_name->token.length] = '\0';
                int key_constant = bal_bytecode_add_string(program, key);
                if (key_constant < 0 || !bal_bytecode_emit(program, BAL_BC_DUP, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STRING_CONSTANT, key_constant) ||
                    !emit_expression(initial, program, locals, error) ||
                    !bal_bytecode_emit(program, BAL_BC_OBJECT_SET, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_POP, 0))
                    return error && error->message[0] ? 0 : compile_error(error, "class field initialization emission failed");
                }
            }
            if (initializer) {
                size_t fn_index = compiled_function_count;
                for (size_t i = 0; i < compiled_function_count; ++i)
                    if (compiled_functions[i] == initializer) { fn_index = i; break; }
                if (fn_index == compiled_function_count || compiled_function_arities[fn_index] != argc + 1)
                    return compile_error(error, "class constructor argument count mismatch or unsupported init method");
                if (!bal_bytecode_emit(program, BAL_BC_DUP, 0)) return compile_error(error, "bytecode instruction limit exceeded");
                for (const BalAstNode *arg = args->child; arg; arg = arg->next)
                    if (!emit_expression(arg, program, locals, error)) return 0;
                if (!bal_bytecode_emit(program, BAL_BC_CALL, (int)fn_index) ||
                    !bal_bytecode_emit(program, BAL_BC_POP, 0))
                    return compile_error(error, "constructor call emission failed");
            } else if (argc != 0) return compile_error(error, "class has no init() constructor for supplied arguments");
            return 1;
        }
        BalOpcode map_opcode; int is_map_builtin = 1; size_t expected = 0;
        if (builtin_len == 3 && memcmp(builtin, "map", 3) == 0) { map_opcode = BAL_BC_MAP_NEW; expected = 0; }
        else if (builtin_len == 3 && memcmp(builtin, "set", 3) == 0) { map_opcode = BAL_BC_MAP_SET; expected = 3; }
        else if (builtin_len == 3 && memcmp(builtin, "get", 3) == 0) { map_opcode = BAL_BC_MAP_GET; expected = 2; }
        else if (builtin_len == 7 && memcmp(builtin, "has_key", 7) == 0) { map_opcode = BAL_BC_MAP_HAS_KEY; expected = 2; }
        else if (builtin_len == 4 && memcmp(builtin, "keys", 4) == 0) { map_opcode = BAL_BC_MAP_KEYS; expected = 1; }
        else if (builtin_len == 6 && memcmp(builtin, "object", 6) == 0) { map_opcode = BAL_BC_OBJECT_NEW; expected = 0; }
        else if (builtin_len == 12 && memcmp(builtin, "set_property", 12) == 0) { map_opcode = BAL_BC_OBJECT_SET; expected = 3; }
        else if (builtin_len == 12 && memcmp(builtin, "get_property", 12) == 0) { map_opcode = BAL_BC_OBJECT_GET; expected = 2; }
        else if (builtin_len == 12 && memcmp(builtin, "has_property", 12) == 0) { map_opcode = BAL_BC_OBJECT_HAS_PROPERTY; expected = 2; }
        else is_map_builtin = 0;
        if (is_map_builtin) {
            if (argc != expected) return compile_error(error, "map built-in received the wrong number of arguments");
            for (const BalAstNode *a = args->child; a; a = a->next)
                if (!emit_expression(a, program, locals, error)) return 0;
            return bal_bytecode_emit(program, map_opcode, 0) || compile_error(error, "bytecode instruction limit exceeded");
        }
        if (callee->token.length == 7 && memcmp(callee->token.start, "type_of", 7) == 0) {
            const BalAstNode *argument = args->child;
            if (!argument || argument->next) return compile_error(error, "type_of() requires exactly one argument");
            if (!emit_expression(argument, program, locals, error)) return 0;
            return bal_bytecode_emit(program, BAL_BC_TYPE_OF, 0) || compile_error(error, "type_of emission failed");
        }
        if (callee->token.length == 6 && memcmp(callee->token.start, "length", 6) == 0) {
            const BalAstNode *argument = args->child;
            if (!argument || argument->next)
                return compile_error(error, "length() requires exactly one array argument");
            if (!emit_expression(argument, program, locals, error)) return 0;
            return bal_bytecode_emit(program, BAL_BC_ARRAY_LENGTH, 0) ||
                   compile_error(error, "bytecode instruction limit exceeded");
        }
        int callable_slot = find_local(locals, callee->token);
        if (callable_slot >= 0) {
            size_t argument_count = 0;
            if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, callable_slot))
                return compile_error(error, "closure load emission failed");
            for (const BalAstNode *arg = args->child; arg; arg = arg->next) {
                if (!emit_expression(arg, program, locals, error)) return 0;
                argument_count++;
            }
            if (argument_count > 255) return compile_error(error, "remembered function argument limit exceeded");
            return bal_bytecode_emit(program, BAL_BC_CALL_CLOSURE, (int)argument_count) ||
                   compile_error(error, "remembered function call emission failed");
        }
        size_t function_index = compiled_function_count;
        for (size_t i = 0; i < compiled_function_count; ++i)
            if (same_name(compiled_function_names[i], callee->token)) {
                function_index = i;
                break;
            }
        if (function_index == compiled_function_count)
            return compile_error(error, "unknown function in bytecode program");
        size_t argument_count = 0;
        for (const BalAstNode *arg = args->child; arg; arg = arg->next) {
            if (!emit_expression(arg, program, locals, error)) return 0;
            argument_count++;
        }
        if (argument_count != compiled_function_arities[function_index])
            return compile_error(error, "function argument count mismatch");
        if (node->declared_type[0]) {
            const BalAstNode *target_function = compiled_functions[function_index];
            if (!target_function->generic_parameter_count || target_function->generic_parameter_count > 8 || function_index >= 64)
                return compile_error(error, "explicit type arguments require a generic function");
            size_t supplied = 1; for (const char *p = node->declared_type; *p; ++p) if (*p == ',') supplied++;
            if (supplied != target_function->generic_parameter_count)
                return compile_error(error, "explicit generic type argument count does not match function declaration");
            int types_index = bal_bytecode_add_string(program, node->declared_type);
            if (types_index < 0 || types_index > (INT_MAX >> 6)) return compile_error(error, "explicit generic type metadata limit exceeded");
            return bal_bytecode_emit(program, BAL_BC_CALL_GENERIC, (types_index << 6) | (int)function_index) ||
                   compile_error(error, "generic function call emission failed");
        }
        return bal_bytecode_emit(program, BAL_BC_CALL, (int)function_index) ||
               compile_error(error, "bytecode instruction limit exceeded");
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
            if (statement->declared_type[0] && is_class_type_name(statement->declared_type))
                return compile_error(error, "class-specific typed variables currently use the AST runtime");
            const BalAstNode *name=statement->child, *value=name?name->next:NULL;
            if(!name||name->kind!=BAL_N_IDENTIFIER||!value||value->next) return compile_error(error,"malformed variable declaration");
            int slot=add_local(locals,name->token);
            if(slot<0) return compile_error(error,"duplicate variable or local limit exceeded");
            if (statement->declared_type[0]) {
                size_t local_index = (size_t)slot - locals->base;
                snprintf(locals->declared_types[local_index], sizeof(locals->declared_types[local_index]), "%s", statement->declared_type);
            }
            if(!emit_expression(value,program,locals,error)) return 0;
            if (statement->declared_type[0]) {
                int type_index = bal_bytecode_add_string(program, statement->declared_type);
                if (type_index < 0 || !bal_bytecode_emit(program, BAL_BC_CHECK_TYPE, type_index))
                    return compile_error(error, "typed variable check emission failed");
            }
            if(!bal_bytecode_emit(program,BAL_BC_STORE_LOCAL,slot))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if (statement->kind == BAL_N_MEMBER_ASSIGN) {
            const BalAstNode *target = statement->child;
            const BalAstNode *value = target ? target->next : NULL;
            const BalAstNode *receiver = target && target->kind == BAL_N_MEMBER ? target->child : NULL;
            const BalAstNode *property = receiver ? receiver->next : NULL;
            char key[BAL_BC_MAX_STRING];
            if (!target || target->kind != BAL_N_MEMBER || !receiver || !property ||
                property->kind != BAL_N_IDENTIFIER || property->next || !value || value->next ||
                !property->token.start || property->token.length == 0 || property->token.length >= sizeof(key))
                return compile_error(error, "malformed object property assignment");
            memcpy(key, property->token.start, property->token.length); key[property->token.length] = '\0';
            int constant = bal_bytecode_add_string(program, key);
            int static_class = receiver && receiver->kind == BAL_N_IDENTIFIER ? find_class_index(receiver->token) : -1;
            if (constant < 0 ||
                !(static_class >= 0 ? bal_bytecode_emit(program, BAL_BC_CLASS_STATIC_OBJECT, static_class) : emit_expression(receiver, program, locals, error)) ||
                !bal_bytecode_emit(program, BAL_BC_STRING_CONSTANT, constant) ||
                !emit_expression(value, program, locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_OBJECT_SET, 0))
                return error && error->message[0] ? 0 : compile_error(error, "bytecode property assignment emission failed");
            if (!bal_bytecode_emit(program, BAL_BC_POP, 0)) return compile_error(error, "bytecode instruction limit exceeded");
        } else if (statement->kind == BAL_N_INDEX_ASSIGN) {
            const BalAstNode *target = statement->child;
            const BalAstNode *value = target ? target->next : NULL;
            const BalAstNode *array = target && target->kind == BAL_N_INDEX ? target->child : NULL;
            const BalAstNode *index = array ? array->next : NULL;
            if (!target || target->kind != BAL_N_INDEX || !array || !index ||
                index->next || !value || value->next)
                return compile_error(error, "malformed array assignment");
            if (!emit_expression(array, program, locals, error) ||
                !emit_expression(index, program, locals, error) ||
                !emit_expression(value, program, locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_ARRAY_SET, 0))
                return error && error->message[0] ? 0 :
                    compile_error(error, "bytecode instruction limit exceeded");
        } else if(statement->kind==BAL_N_ASSIGN) {
            const BalAstNode *value=statement->child; int slot=find_local(locals,statement->token);
            if(!value||value->next) return compile_error(error,"malformed variable assignment");
            /* Friendly assignment creates a local on first use, then updates it. */
            if(slot<0) slot=add_local(locals,statement->token);
            if(slot<0) return compile_error(error,"bytecode local limit exceeded");
            if(!emit_expression(value,program,locals,error)) return 0;
            if ((size_t)slot >= locals->base) {
                size_t local_index = (size_t)slot - locals->base;
                if (local_index < BAL_BC_MAX_LOCALS && locals->declared_types[local_index][0]) {
                    int type_index = bal_bytecode_add_string(program, locals->declared_types[local_index]);
                    if (type_index < 0 || !bal_bytecode_emit(program, BAL_BC_CHECK_TYPE, type_index))
                        return compile_error(error, "typed assignment check emission failed");
                }
            }
            if(!bal_bytecode_emit(program,BAL_BC_STORE_LOCAL,slot))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if (statement->kind == BAL_N_EXPRESSION) {
            if (!statement->child || statement->child->next ||
                !emit_expression(statement->child, program, locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_POP, 0))
                return error && error->message[0] ? 0 : compile_error(error, "bytecode instruction limit exceeded");
        } else if(statement->kind==BAL_N_RETURN) {
            const BalAstNode *value=statement->child;
            if (!locals->base) {
                if (!value || value->next || !emit_expression(value,program,locals,error))
                    return error && error->message[0] ? 0 : compile_error(error,"malformed return statement");
                for (size_t depth = 0; depth < active_try_depth; ++depth)
                    if (!bal_bytecode_emit(program, BAL_BC_TRY_END, 0))
                        return compile_error(error, "try/catch cleanup emission failed");
                if (!bal_bytecode_emit(program,BAL_BC_RETURN,0)) return compile_error(error,"bytecode instruction limit exceeded");
            } else return compile_error(error,"return is only supported inside bytecode functions");
        } else if(statement->kind==BAL_N_SHOW) {
            const BalAstNode *value=statement->child;
            if(!value||value->next) return compile_error(error,"malformed show statement");
            if(!emit_expression(value,program,locals,error)) return 0;
            if (locals->base && !bal_bytecode_emit(program, BAL_BC_DUP, 0))
                return compile_error(error, "bytecode instruction limit exceeded");
            if (!bal_bytecode_emit(program, BAL_BC_PRINT, 0) ||
                (locals->base && !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, 0)))
                return error&&error->message[0]?0:compile_error(error,"bytecode instruction limit exceeded");
        } else if (statement->kind == BAL_N_TRY_CATCH) {
            const BalAstNode *try_block = statement->child;
            const BalAstNode *catch_name = try_block ? try_block->next : NULL;
            const BalAstNode *catch_block = catch_name ? catch_name->next : NULL;
            if (!try_block || try_block->kind != BAL_N_BLOCK || !catch_name ||
                catch_name->kind != BAL_N_IDENTIFIER || !catch_block ||
                catch_block->kind != BAL_N_BLOCK || catch_block->next)
                return compile_error(error, "malformed try/catch statement");
            int catch_slot = find_local(locals, catch_name->token);
            if (catch_slot < 0) catch_slot = add_local(locals, catch_name->token);
            if (catch_slot < 0 || catch_slot >= 128)
                return compile_error(error, "try/catch error variable local limit exceeded");
            size_t handler_instruction = program->instruction_count;
            if (!bal_bytecode_emit(program, BAL_BC_TRY_BEGIN, 0))
                return compile_error(error, "try handler emission failed");
            active_try_depth++;
            int try_body_ok = emit_statements(try_block->child, program, locals, error);
            active_try_depth--;
            if (!try_body_ok || !bal_bytecode_emit(program, BAL_BC_TRY_END, 0))
                return error && error->message[0] ? 0 : compile_error(error, "try block compilation failed");
            size_t skip_catch = program->instruction_count;
            if (!bal_bytecode_emit(program, BAL_BC_JUMP, 0))
                return compile_error(error, "catch jump emission failed");
            size_t catch_target = program->instruction_count;
            if (catch_target > 8191)
                return compile_error(error, "bytecode catch target exceeds encoding limit");
            program->instructions[handler_instruction].operand = (int)((catch_target << 7) | (size_t)catch_slot);
            if (!emit_statements(catch_block->child, program, locals, error)) return 0;
            program->instructions[skip_catch].operand = (int)program->instruction_count;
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
        } else if (statement->kind == BAL_N_SWITCH) {
            const BalAstNode *selector = statement->child;
            if (!selector) return compile_error(error, "malformed switch statement");
            int selector_slot = -1;
            if (!add_temporary_local(locals, &selector_slot, error) ||
                !emit_expression(selector, program, locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, selector_slot))
                return error && error->message[0] ? 0 : compile_error(error, "switch selector setup failed");
            const BalAstNode *arms[128];
            size_t arm_count = 0;
            const BalAstNode *fallback = NULL;
            size_t body_jumps[128];
            size_t body_jump_count = 0;
            size_t end_jumps[128];
            size_t end_jump_count = 0;
            for (const BalAstNode *arm = selector->next; arm; arm = arm->next) {
                if (arm_count >= 128) return compile_error(error, "switch case limit exceeded");
                if (arm->kind == BAL_N_DEFAULT) {
                    if (fallback) return compile_error(error, "duplicate default switch arm");
                    if (!arm->child || arm->child->kind != BAL_N_BLOCK || arm->child->next)
                        return compile_error(error, "malformed default switch arm");
                    fallback = arm;
                } else if (arm->kind == BAL_N_CASE) {
                    const BalAstNode *case_value = arm->child;
                    const BalAstNode *case_body = case_value ? case_value->next : NULL;
                    if (!case_value || !case_body || case_body->kind != BAL_N_BLOCK || case_body->next)
                        return compile_error(error, "malformed switch case arm");
                    arms[arm_count++] = arm;
                    if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, selector_slot) ||
                        !emit_expression(case_value, program, locals, error) ||
                        !bal_bytecode_emit(program, BAL_BC_EQUAL, 0))
                        return error && error->message[0] ? 0 : compile_error(error, "switch comparison emission failed");
                    size_t next_case = program->instruction_count;
                    if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0))
                        return compile_error(error, "switch comparison jump failed");
                    if (body_jump_count >= 128 || !bal_bytecode_emit(program, BAL_BC_JUMP, 0))
                        return compile_error(error, "switch case jump limit exceeded");
                    body_jumps[body_jump_count++] = program->instruction_count - 1;
                    program->instructions[next_case].operand = (int)program->instruction_count;
                } else return compile_error(error, "invalid switch arm");
            }
            size_t fallback_jump = program->instruction_count;
            if (!bal_bytecode_emit(program, BAL_BC_JUMP, 0))
                return compile_error(error, "switch default jump emission failed");
            if (!switch_push(error)) return 0;
            for (size_t i = 0; i < arm_count; ++i) {
                const BalAstNode *case_value = arms[i]->child;
                const BalAstNode *case_body = case_value->next;
                program->instructions[body_jumps[i]].operand = (int)program->instruction_count;
                if (!emit_statements(case_body->child, program, locals, error)) return 0;
                if (end_jump_count >= 128 || !bal_bytecode_emit(program, BAL_BC_JUMP, 0))
                    return compile_error(error, "switch exit jump limit exceeded");
                end_jumps[end_jump_count++] = program->instruction_count - 1;
            }
            if (fallback) {
                program->instructions[fallback_jump].operand = (int)program->instruction_count;
                if (!emit_statements(fallback->child->child, program, locals, error)) return 0;
            } else {
                program->instructions[fallback_jump].operand = (int)program->instruction_count;
            }
            size_t switch_end = program->instruction_count;
            for (size_t i = 0; i < end_jump_count; ++i)
                program->instructions[end_jumps[i]].operand = (int)switch_end;
            loop_pop_and_patch(program, 0, switch_end);
        } else if (statement->kind == BAL_N_REPEAT) {
            const BalAstNode *count = statement->child;
            const BalAstNode *body = count ? count->next : NULL;
            if (!count || !body || body->kind != BAL_N_BLOCK || body->next)
                return compile_error(error, "malformed repeat statement");
            int counter_slot = -1;
            if (!add_temporary_local(locals, &counter_slot, error)) return 0;
            if (!emit_expression(count, program, locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_REPEAT_CHECK, 0) ||
                !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, counter_slot))
                return error && error->message[0] ? 0 : compile_error(error, "repeat count emission failed");
            size_t loop_start = program->instruction_count;
            int zero = bal_bytecode_add_constant(program, 0.0);
            int one = bal_bytecode_add_constant(program, 1.0);
            if (zero < 0 || one < 0 ||
                !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, counter_slot) ||
                !bal_bytecode_emit(program, BAL_BC_CONSTANT, zero) ||
                !bal_bytecode_emit(program, BAL_BC_GREATER, 0))
                return compile_error(error, "repeat loop condition emission failed");
            size_t exit_jump = program->instruction_count;
            if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0) ||
                !loop_push(loop_start, 0, 0, error) ||
                !emit_statements(body->child, program, locals, error)) return 0;
            size_t continue_target = program->instruction_count;
            if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, counter_slot) ||
                !bal_bytecode_emit(program, BAL_BC_CONSTANT, one) ||
                !bal_bytecode_emit(program, BAL_BC_SUBTRACT, 0) ||
                !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, counter_slot) ||
                !bal_bytecode_emit(program, BAL_BC_JUMP, (int)loop_start))
                return error && error->message[0] ? 0 : compile_error(error, "repeat loop body emission failed");
            program->instructions[exit_jump].operand = (int)program->instruction_count;
            loop_pop_and_patch(program, continue_target, program->instruction_count);
        } else if(statement->kind==BAL_N_WHILE) {
            const BalAstNode *condition=statement->child;
            const BalAstNode *body=condition?condition->next:NULL;
            if(!condition||!body||body->kind!=BAL_N_BLOCK||body->next) return compile_error(error,"malformed while statement");
            size_t loop_start=program->instruction_count;
            if(!emit_expression(condition,program,locals,error)) return 0;
            size_t exit_jump=program->instruction_count;
            if(!bal_bytecode_emit(program,BAL_BC_JUMP_IF_FALSE,0) ||
               !loop_push(loop_start, 1, loop_start, error)) return compile_error(error,"bytecode loop setup failed");
            if(!emit_statements(body->child,program,locals,error)) return 0;
            if(!bal_bytecode_emit(program,BAL_BC_JUMP,(int)loop_start)) return compile_error(error,"bytecode instruction limit exceeded");
            program->instructions[exit_jump].operand=(int)program->instruction_count;
            loop_pop_and_patch(program, loop_start, program->instruction_count);
        } else if (statement->kind == BAL_N_FOR) {
            const BalAstNode *variable = statement->child;
            const BalAstNode *iterable = variable ? variable->next : NULL;
            const BalAstNode *body = iterable ? iterable->next : NULL;
            if (!variable || variable->kind != BAL_N_IDENTIFIER || !iterable ||
                !body || body->kind != BAL_N_BLOCK || body->next)
                return compile_error(error, "malformed for-in statement");
            int variable_slot = find_local(locals, variable->token);
            if (variable_slot < 0) variable_slot = add_local(locals, variable->token);
            if (variable_slot < 0) return compile_error(error, "for-in variable local limit exceeded");
            int current_slot = -1, end_slot = -1, direction_slot = -1;
            if (iterable->kind == BAL_N_RANGE) {
                const BalAstNode *first = iterable->child;
                const BalAstNode *last = first ? first->next : NULL;
                if (!first || !last || last->next)
                    return compile_error(error, "malformed numeric range");
                if (!add_temporary_local(locals, &current_slot, error) ||
                    !add_temporary_local(locals, &end_slot, error) ||
                    !add_temporary_local(locals, &direction_slot, error)) return 0;
                int one = bal_bytecode_add_constant(program, 1.0);
                if (one < 0 || !emit_expression(first, program, locals, error) ||
                    !bal_bytecode_emit(program, BAL_BC_RANGE_CHECK, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, current_slot) ||
                    !emit_expression(last, program, locals, error) ||
                    !bal_bytecode_emit(program, BAL_BC_RANGE_CHECK, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, end_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, end_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LESS_EQUAL, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, direction_slot))
                    return error && error->message[0] ? 0 : compile_error(error, "numeric range setup failed");
                size_t loop_start = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, direction_slot))
                    return compile_error(error, "numeric range condition failed");
                size_t descending_jump = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, end_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LESS_EQUAL, 0))
                    return compile_error(error, "numeric range ascending condition failed");
                size_t ascending_exit = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0))
                    return compile_error(error, "numeric range exit failed");
                size_t body_jump = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP, 0))
                    return compile_error(error, "numeric range body jump failed");
                program->instructions[descending_jump].operand = (int)program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, end_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_GREATER_EQUAL, 0))
                    return compile_error(error, "numeric range descending condition failed");
                size_t descending_exit = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0))
                    return compile_error(error, "numeric range descending exit failed");
                size_t body_start = program->instruction_count;
                program->instructions[body_jump].operand = (int)body_start;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, variable_slot) ||
                    !loop_push(loop_start, 0, 0, error) ||
                    !emit_statements(body->child, program, locals, error)) return 0;
                size_t continue_target = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, direction_slot))
                    return compile_error(error, "numeric range increment failed");
                size_t decrement_jump = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_CONSTANT, one) ||
                    !bal_bytecode_emit(program, BAL_BC_ADD, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, current_slot))
                    return compile_error(error, "numeric range increment failed");
                size_t increment_back = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP, (int)loop_start))
                    return compile_error(error, "numeric range loop jump failed");
                program->instructions[decrement_jump].operand = (int)program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_CONSTANT, one) ||
                    !bal_bytecode_emit(program, BAL_BC_SUBTRACT, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, current_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_JUMP, (int)loop_start))
                    return compile_error(error, "numeric range decrement failed");
                (void)increment_back;
                size_t exit_target = program->instruction_count;
                program->instructions[ascending_exit].operand = (int)exit_target;
                program->instructions[descending_exit].operand = (int)exit_target;
                loop_pop_and_patch(program, continue_target, exit_target);
            } else {
                int collection_slot = -1, index_slot = -1;
                if (!add_temporary_local(locals, &collection_slot, error) ||
                    !add_temporary_local(locals, &index_slot, error) ||
                    !emit_expression(iterable, program, locals, error) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, collection_slot))
                    return error && error->message[0] ? 0 : compile_error(error, "array for-in setup failed");
                int zero = bal_bytecode_add_constant(program, 0.0);
                int one = bal_bytecode_add_constant(program, 1.0);
                if (zero < 0 || one < 0 ||
                    !bal_bytecode_emit(program, BAL_BC_CONSTANT, zero) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, index_slot))
                    return compile_error(error, "array for-in index setup failed");
                size_t loop_start = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, index_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, collection_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_ARRAY_LENGTH, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_LESS, 0))
                    return compile_error(error, "array for-in condition failed");
                size_t exit_jump = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_JUMP_IF_FALSE, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, collection_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, index_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_ARRAY_GET, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, variable_slot) ||
                    !loop_push(loop_start, 0, 0, error) ||
                    !emit_statements(body->child, program, locals, error)) return 0;
                size_t continue_target = program->instruction_count;
                if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, index_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_CONSTANT, one) ||
                    !bal_bytecode_emit(program, BAL_BC_ADD, 0) ||
                    !bal_bytecode_emit(program, BAL_BC_STORE_LOCAL, index_slot) ||
                    !bal_bytecode_emit(program, BAL_BC_JUMP, (int)loop_start))
                    return compile_error(error, "array for-in increment failed");
                size_t exit_target = program->instruction_count;
                program->instructions[exit_jump].operand = (int)exit_target;
                loop_pop_and_patch(program, continue_target, exit_target);
            }
        } else if (statement->kind == BAL_N_BREAK) {
            if (statement->child) return compile_error(error, "malformed break statement");
            if (!loop_emit_break(program, error)) return 0;
        } else if (statement->kind == BAL_N_CONTINUE) {
            if (statement->child) return compile_error(error, "malformed continue statement");
            if (!loop_emit_continue(program, error)) return 0;
        } else if (statement->kind == BAL_N_FUNCTION) {
            if (!locals->base)
                return compile_error(error, "nested functions and closures are not supported by the bytecode compiler yet");
            continue;
        } else if (statement->kind == BAL_N_CLASS || statement->kind == BAL_N_INTERFACE || statement->kind == BAL_N_ENUM) {
            continue;
        } else return compile_error(error,"unsupported statement in bytecode program");
    }
    return 1;
}

#define BAL_BC_IMPORT_LIMIT 64
#define BAL_BC_IMPORT_DEPTH 32
#define BAL_BC_FLAT_NODE_LIMIT 4096
static BalAstNode import_roots[BAL_BC_IMPORT_LIMIT];
static BalAstNode *import_ast_roots[BAL_BC_IMPORT_LIMIT];
static char *import_sources[BAL_BC_IMPORT_LIMIT];
static char import_paths[BAL_BC_IMPORT_LIMIT][512];
static size_t import_count;
static BalAstNode flattened_nodes[BAL_BC_FLAT_NODE_LIMIT];
static size_t flattened_count;
static BalAstNode *flattened_tail;

static int flatten_import_list(const BalAstNode *node, size_t depth,
                               BalBytecodeCompileError *error) {
    for (; node; node = node->next) {
        if (node->kind == BAL_N_IMPORT) {
            const BalAstNode *path_node = node->child;
            char path[512];
            if (!path_node || !path_node->token.start ||
                path_node->token.length < 2 || path_node->token.length >= sizeof(path))
                return compile_error(error, "invalid bytecode module import path");
            memcpy(path, path_node->token.start, path_node->token.length);
            path[path_node->token.length] = '\0';
            size_t length = strlen(path);
            if (path[0] != '"' || path[length - 1] != '"')
                return compile_error(error, "module import path must be a quoted string");
            memmove(path, path + 1, length - 2);
            path[length - 2] = '\0';
            if (!path[0]) return compile_error(error, "module import path cannot be empty");
            size_t i;
            for (i = 0; i < import_count; ++i)
                if (strcmp(import_paths[i], path) == 0) break;
            if (i < import_count) continue;
            if (depth >= BAL_BC_IMPORT_DEPTH || import_count >= BAL_BC_IMPORT_LIMIT)
                return compile_error(error, "bytecode module import depth or count limit exceeded");
            FILE *file = fopen(path, "rb");
            if (!file) return compile_error(error, "could not open imported bytecode module");
            if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return compile_error(error, "could not seek imported bytecode module"); }
            long size = ftell(file);
            if (size < 0 || size > 1024 * 1024 || fseek(file, 0, SEEK_SET) != 0) {
                fclose(file); return compile_error(error, "imported bytecode module exceeds the 1 MB limit");
            }
            char *source = (char *)calloc((size_t)size + 1, 1);
            if (!source) { fclose(file); return compile_error(error, "out of memory loading bytecode module"); }
            size_t got = fread(source, 1, (size_t)size, file);
            int close_status = fclose(file);
            if (got != (size_t)size || close_status != 0) {
                free(source); return compile_error(error, "could not read imported bytecode module");
            }
            BalTokenList tokens = {0}; BalLexError lex_error = {0};
            if (!bal_lex(source, &tokens, &lex_error)) {
                free(source); return compile_error(error, "lexer error in imported bytecode module");
            }
            BalAstNode *module_root = NULL; BalParseError parse_error = {0};
            if (!bal_parse(&tokens, &module_root, &parse_error)) {
                bal_tokens_free(&tokens); free(source);
                return compile_error(error, "parser error in imported bytecode module");
            }
            bal_tokens_free(&tokens);
            i = import_count++;
            snprintf(import_paths[i], sizeof(import_paths[i]), "%s", path);
            import_sources[i] = source;
            import_ast_roots[i] = module_root;
            if (!flatten_import_list(module_root->child, depth + 1, error)) return 0;
            continue;
        }
        if (flattened_count >= BAL_BC_FLAT_NODE_LIMIT)
            return compile_error(error, "bytecode flattened module statement limit exceeded");
        BalAstNode *copy = &flattened_nodes[flattened_count++];
        *copy = *node;
        copy->next = NULL;
        if (flattened_tail) flattened_tail->next = copy;
        else import_roots[0].child = copy;
        flattened_tail = copy;
    }
    return 1;
}

static void reset_import_expansion(void) {
    for (size_t i = 0; i < import_count; ++i) {
        if (import_ast_roots[i]) bal_ast_free(import_ast_roots[i]);
        free(import_sources[i]);
        import_ast_roots[i] = NULL; import_sources[i] = NULL;
        import_paths[i][0] = '\0';
    }
    import_count = 0; flattened_count = 0; flattened_tail = NULL;
    memset(&import_roots[0], 0, sizeof(import_roots[0]));
}

int bal_bytecode_compile_program(const BalAstNode *root, BalBytecode *program,
                                 BalBytecodeCompileError *error) {
    LocalTable locals = {0};
    int saw_show = 0;
    BalAstNode expanded_root = {0};
    if (error) error->message[0] = '\0';
    if (!root || !program || (root->kind != BAL_N_PROGRAM && root->kind != BAL_N_BLOCK))
        return compile_error(error, "expected a BAL program or block");
    reset_import_expansion();
    import_roots[0].kind = BAL_N_PROGRAM;
    if (!flatten_import_list(root->child, 0, error)) { reset_import_expansion(); return 0; }
    expanded_root.kind = BAL_N_PROGRAM;
    expanded_root.child = import_roots[0].child;
    root = &expanded_root;
    bal_bytecode_init(program);
    compiled_function_count = 0;
    compiled_remember_count = 0;
    active_try_depth = 0;
    repeat_local_name_count = 0;
    loop_depth = 0;
    compiled_program_root = root;

    /* Collect enum declarations before compiling member expressions. */
    compiled_enum_count = 0;
    for (const BalAstNode *node = root->child; node; node = node->next) {
        if (node->kind != BAL_N_ENUM) continue;
        const BalAstNode *name = node->child;
        const BalAstNode *members = name ? name->next : NULL;
        if (!name || name->kind != BAL_N_IDENTIFIER || !members || members->kind != BAL_N_BLOCK || members->next || !members->child)
            return compile_error(error, "malformed bytecode enum declaration");
        if (compiled_enum_count >= BAL_BC_MAX_ENUMS) return compile_error(error, "bytecode enum limit exceeded");
        if (find_enum_index(name->token) >= 0) return compile_error(error, "duplicate bytecode enum declaration");
        for (const BalAstNode *m = members->child; m; m=m->next) {
            if (m->kind != BAL_N_IDENTIFIER) return compile_error(error, "invalid bytecode enum member");
            for (const BalAstNode *prior=members->child; prior!=m; prior=prior->next)
                if (same_name(prior->token,m->token)) return compile_error(error, "duplicate bytecode enum member");
        }
        compiled_enum_names[compiled_enum_count]=name->token;
        compiled_enum_nodes[compiled_enum_count++]=node;
    }

    /* Collect declarations first so calls may be forward or recursive. */
    for (const BalAstNode *node = root->child; node; node = node->next) {
        if (node->kind != BAL_N_FUNCTION) continue;
        const BalAstNode *name = node->child;
        const BalAstNode *params = name ? name->next : NULL;
        const BalAstNode *body = params ? params->next : NULL;
        if (!name || name->kind != BAL_N_IDENTIFIER || !params ||
            params->kind != BAL_N_PARAMETERS || !body || body->kind != BAL_N_BLOCK || body->next)
            return compile_error(error, "malformed function declaration");
        if (compiled_function_count >= BAL_BC_MAX_FUNCTIONS)
            return compile_error(error, "bytecode function limit exceeded");
        for (size_t i = 0; i < compiled_function_count; ++i)
            if (same_name(compiled_function_names[i], name->token))
                return compile_error(error, "duplicate function declaration");
        size_t arity = 0;
        for (const BalAstNode *param = params->child; param; param = param->next) {
            if (param->kind != BAL_N_IDENTIFIER) return compile_error(error, "invalid function parameter");
            for (const BalAstNode *prior = params->child; prior != param; prior = prior->next)
                if (same_name(prior->token, param->token)) return compile_error(error, "duplicate function parameter");
            arity++;
        }
        compiled_functions[compiled_function_count] = node;
        compiled_function_names[compiled_function_count] = name->token;
        compiled_function_arities[compiled_function_count] = arity;
        compiled_function_is_method[compiled_function_count] = 0;
        compiled_function_is_static[compiled_function_count] = 0;
        compiled_function_owner[compiled_function_count] = (size_t)-1;
        compiled_function_count++;
    }

    compiled_class_count = 0;
    for (const BalAstNode *node = root->child; node; node = node->next) {
        if (node->kind != BAL_N_CLASS) continue;
        const BalAstNode *name = node->child;
        const BalAstNode *next = name ? name->next : NULL;
        const BalAstNode *parent = next && next->kind == BAL_N_IDENTIFIER ? next : NULL;
        const BalAstNode *interfaces = parent ? parent->next : next;
        const BalAstNode *body = interfaces ? interfaces->next : NULL;
        if (!name || name->kind != BAL_N_IDENTIFIER ||
            !interfaces || interfaces->kind != BAL_N_INTERFACES || !body || body->kind != BAL_N_BLOCK ||
            body->next || node->is_abstract)
            return compile_error(error, "malformed or abstract bytecode class declaration");
        if (compiled_class_count >= BAL_BC_MAX_FUNCTIONS)
            return compile_error(error, "bytecode class limit exceeded");
        for (size_t i = 0; i < compiled_class_count; ++i)
            if (same_name(compiled_class_names[i], name->token))
                return compile_error(error, "duplicate bytecode class declaration");
        compiled_classes[compiled_class_count] = node;
        compiled_class_names[compiled_class_count] = name->token;
        compiled_class_count++;
    }

    if (compiled_class_count > BAL_BC_MAX_OBJECTS)
        return compile_error(error, "bytecode class static-storage limit exceeded");
    program->class_count = compiled_class_count;
    for (size_t c = 0; c < compiled_class_count; ++c) {
        const BalAstNode *parent_node = class_parent_node(c);
        int parent = parent_class_index(c);
        if (parent_node && parent < 0)
            return compile_error(error, "unknown bytecode parent class");
        if (parent >= (int)c) return compile_error(error, "parent bytecode class must be declared before its child");
        program->class_parents[c] = parent;
        const BalAstNode *body = class_body_node(c);
        for (const BalAstNode *field = body ? body->child : NULL; field; field = field->next) {
            if (field->kind != BAL_N_LET) continue;
            const BalAstNode *field_name = field->child;
            if (!field_name || field_name->kind != BAL_N_IDENTIFIER || program->field_count >= BAL_BC_MAX_FIELDS)
                return compile_error(error, "invalid or excessive bytecode class fields");
            char field_text[BAL_BC_MAX_STRING];
            if (!field_name->token.start || field_name->token.length >= sizeof(field_text)) return compile_error(error, "invalid bytecode field name");
            memcpy(field_text, field_name->token.start, field_name->token.length); field_text[field_name->token.length] = '\0';
            int field_name_index = bal_bytecode_add_string(program, field_text);
            if (field_name_index < 0) return compile_error(error, "field name constant limit exceeded");
            BalBytecodeField *metadata = &program->fields[program->field_count++];
            metadata->owner_class = (int)c; metadata->name_string = field_name_index;
            metadata->type_string = field->declared_type[0] ? bal_bytecode_add_string(program, field->declared_type) : -1;
            if (field->declared_type[0] && metadata->type_string < 0)
                return compile_error(error, "class field type metadata limit exceeded");
            metadata->is_static = field->is_static; metadata->is_private = field->visibility == 1; metadata->is_protected = field->visibility == 2;
        }
        for (const BalAstNode *method = body ? body->child : NULL; method; method = method->next) {
            if (method->kind != BAL_N_FUNCTION) continue;
            const BalAstNode *method_name = method->child;
            const BalAstNode *params = method_name ? method_name->next : NULL;
            const BalAstNode *method_body = params ? params->next : NULL;
            if (!method_name || !params || params->kind != BAL_N_PARAMETERS || !method_body || method_body->kind != BAL_N_BLOCK || method_body->next || method->is_abstract)
                return compile_error(error, "bytecode class methods must be concrete instance methods");
            if (compiled_function_count >= BAL_BC_MAX_FUNCTIONS)
                return compile_error(error, "bytecode function limit exceeded");
            size_t declared_arity = method->is_static ? 0 : 1;
            for (const BalAstNode *param = params->child; param; param = param->next) declared_arity++;
            for (size_t i = 0; i < compiled_function_count; ++i)
                if (same_name(compiled_function_names[i], method_name->token)) {
                    int is_init = method_name->token.length == 4 && memcmp(method_name->token.start, "init", 4) == 0;
                    if (!compiled_function_is_method[i]) return compile_error(error, "duplicate bytecode function or method name");
                    if (is_init) {
                        if (compiled_function_owner[i] == c && compiled_function_arities[i] == declared_arity)
                            return compile_error(error, "duplicate constructor overload signature");
                        continue;
                    }
                    int ancestor = parent_class_index(c);
                    int inherited_override = 0;
                    while (ancestor >= 0) { if ((size_t)ancestor == compiled_function_owner[i]) { inherited_override = 1; break; } ancestor = parent_class_index((size_t)ancestor); }
                    if (!inherited_override) return compile_error(error, "duplicate bytecode method name outside an inheritance chain");
                }
            size_t arity = declared_arity;
            for (const BalAstNode *param = params->child; param; param = param->next)
                for (const BalAstNode *prior = params->child; prior != param; prior = prior->next)
                    if (same_name(prior->token, param->token)) return compile_error(error, "duplicate method parameter");
            compiled_functions[compiled_function_count] = method;
            compiled_function_names[compiled_function_count] = method_name->token;
            compiled_function_arities[compiled_function_count] = arity;
            compiled_function_is_method[compiled_function_count] = 1;
            compiled_function_is_static[compiled_function_count] = method->is_static;
            compiled_function_owner[compiled_function_count] = c;
            compiled_function_count++;
        }
    }

    /* Validate every declared interface against the class and its ancestors. */
    for (size_t c = 0; c < compiled_class_count; ++c) {
        const BalAstNode *interfaces = class_interfaces_node(c);
        for (const BalAstNode *required = interfaces ? interfaces->child : NULL;
             required; required = required->next) {
            const BalAstNode *interface_node = find_interface(required->token);
            const BalAstNode *interface_name = interface_node ? interface_node->child : NULL;
            const BalAstNode *interface_body = interface_name ? interface_name->next : NULL;
            if (!interface_node || !interface_body || interface_body->kind != BAL_N_BLOCK || interface_body->next)
                return compile_error(error, "unknown or malformed bytecode interface");
            for (const BalAstNode *signature = interface_body->child; signature; signature = signature->next) {
                if (signature->kind != BAL_N_FUNCTION || !signature->is_abstract)
                    return compile_error(error, "bytecode interfaces may contain method signatures only");
                const BalAstNode *required_name = signature->child;
                const BalAstNode *required_params = required_name ? required_name->next : NULL;
                if (!required_name || !required_params || required_params->kind != BAL_N_PARAMETERS)
                    return compile_error(error, "malformed bytecode interface method signature");
                size_t required_arity = 1;
                for (const BalAstNode *param = required_params->child; param; param = param->next)
                    required_arity++;
                int implementation = find_method_in_class_chain(c, required_name->token);
                if (implementation < 0 || compiled_function_arities[implementation] != required_arity)
                    return compile_error(error, "class does not implement an interface method with matching arity");
            }
        }
    }

    /* Allocate each class's static storage as a VM-owned object and initialize declared static fields. */
    for (size_t c = 0; c < compiled_class_count; ++c) {
        const BalAstNode *body = class_body_node(c);
        for (const BalAstNode *field = body ? body->child : NULL; field; field = field->next) {
            if (field->kind != BAL_N_LET || !field->is_static) continue;
            const BalAstNode *field_name = field->child;
            const BalAstNode *initial = field_name ? field_name->next : NULL;
            if (!field_name || field_name->kind != BAL_N_IDENTIFIER || !initial || initial->next ||
                (initial->kind != BAL_N_NUMBER && initial->kind != BAL_N_STRING))
                return compile_error(error, "static fields require public number or string literal defaults");
            char key[BAL_BC_MAX_STRING];
            if (!field_name->token.start || field_name->token.length == 0 || field_name->token.length >= sizeof(key))
                return compile_error(error, "invalid static field name");
            memcpy(key, field_name->token.start, field_name->token.length); key[field_name->token.length] = '\0';
            int key_constant = bal_bytecode_add_string(program, key);
            if (key_constant < 0 || !bal_bytecode_emit(program, BAL_BC_CLASS_STATIC_OBJECT, (int)c) ||
                !bal_bytecode_emit(program, BAL_BC_STRING_CONSTANT, key_constant) ||
                !emit_expression(initial, program, &locals, error) ||
                !bal_bytecode_emit(program, BAL_BC_OBJECT_SET, 0) || !bal_bytecode_emit(program, BAL_BC_POP, 0))
                return error && error->message[0] ? 0 : compile_error(error, "static field initialization emission failed");
        }
    }

    if (!collect_remembers(root, 0)) return compile_error(error, "remembered function nesting or count limit exceeded");

    /* Main-program local zero captures the most recent show result. */
    locals.base = 1;
    if (!emit_statements(root->child, program, &locals, error)) return 0;
    for (size_t i = 0; i < program->instruction_count; ++i)
        if (program->instructions[i].opcode == BAL_BC_STORE_LOCAL &&
            program->instructions[i].operand == 0) saw_show = 1;
    if (!saw_show) return compile_error(error, "program must contain at least one show statement");
    program->local_count = locals.count + 1;
    if (!bal_bytecode_emit(program, BAL_BC_LOAD_LOCAL, 0) ||
        !bal_bytecode_emit(program, BAL_BC_RETURN, 0))
        return compile_error(error, "bytecode instruction limit exceeded");
    program->main_end = program->instruction_count;

    /* Emit each function into its own verified code region and local frame. */
    for (size_t i = 0; i < compiled_function_count; ++i) {
        const BalAstNode *function = compiled_functions[i];
        compiling_function_index = i;
        const BalAstNode *params = function->child->next;
        const BalAstNode *body = params->next;
        LocalTable function_locals = {0};
        function_locals.base = 0;
        if (compiled_function_is_method[i] && !compiled_function_is_static[i]) {
            BalToken this_token = function->token;
            this_token.start = "this"; this_token.length = 4;
            if (add_local(&function_locals, this_token) < 0)
                return compile_error(error, "method receiver local allocation failed");
        }
        for (const BalAstNode *param = params->child; param; param = param->next)
            if (add_local(&function_locals, param->token) < 0)
                return compile_error(error, "function parameter limit exceeded");
        size_t entry = program->instruction_count;
        if (!emit_statements(body->child, program, &function_locals, error)) return 0;
        int zero = bal_bytecode_add_constant(program, 0.0);
        if (zero < 0 || !bal_bytecode_emit(program, BAL_BC_CONSTANT, zero) ||
            !bal_bytecode_emit(program, BAL_BC_RETURN, 1))
            return compile_error(error, "bytecode instruction or constant limit exceeded");
        int added_function = bal_bytecode_add_function(program, entry, program->instruction_count,
                                      compiled_function_arities[i], function_locals.count);
        if (added_function < 0) return compile_error(error, "bytecode function metadata limit exceeded");
        BalBytecodeFunction *function_metadata = &program->functions[added_function];
        function_metadata->generic_parameter_count = function->generic_parameter_count;
        if (function_metadata->generic_parameter_count > 8) return compile_error(error, "generic parameter metadata limit exceeded");
        for (size_t gi = 0; gi < function_metadata->generic_parameter_count; ++gi) {
            int generic_name = bal_bytecode_add_string(program, function->generic_parameters[gi]);
            if (generic_name < 0) return compile_error(error, "generic parameter name metadata limit exceeded");
            function_metadata->generic_parameter_strings[gi] = generic_name;
        }
        size_t parameter_slot = compiled_function_is_method[i] && !compiled_function_is_static[i] ? 1 : 0;
        for (const BalAstNode *param = params->child; param; param = param->next, ++parameter_slot) {
            if (param->declared_type[0]) {
                int type_index = bal_bytecode_add_string(program, param->declared_type);
                if (type_index < 0 || parameter_slot >= BAL_BC_MAX_LOCALS)
                    return compile_error(error, "typed parameter metadata limit exceeded");
                function_metadata->parameter_type_strings[parameter_slot] = type_index;
            }
        }
        if (body->declared_type[0]) {
            int type_index = bal_bytecode_add_string(program, body->declared_type);
            if (type_index < 0) return compile_error(error, "typed return metadata limit exceeded");
            function_metadata->return_type_string = type_index;
        }
        if (compiled_function_is_method[i]) {
            char method_name[BAL_BC_MAX_STRING];
            if (!compiled_function_names[i].start || compiled_function_names[i].length >= sizeof(method_name)) return compile_error(error, "invalid method name");
            memcpy(method_name, compiled_function_names[i].start, compiled_function_names[i].length); method_name[compiled_function_names[i].length] = '\0';
            int name_constant = bal_bytecode_add_string(program, method_name);
            if (name_constant < 0) return compile_error(error, "method name constant limit exceeded");
            program->functions[added_function].is_method = 1;
            program->functions[added_function].is_static = compiled_function_is_static[i];
            program->functions[added_function].is_private = function->visibility == 1;
            program->functions[added_function].is_protected = function->visibility == 2;
            program->functions[added_function].owner_class = (int)compiled_function_owner[i];
            program->functions[added_function].method_name_string = name_constant;
        }
    }

    for (size_t ri = 0; ri < compiled_remember_count; ++ri) {
        const BalAstNode *remember = compiled_remembers[ri];
        const BalAstNode *capture_name = remember->child;
        const BalAstNode *initial = capture_name ? capture_name->next : NULL;
        const BalAstNode *body = initial ? initial->next : NULL;
        LocalTable closure_locals = {0};
        if (!capture_name || !body || body->kind != BAL_N_BLOCK ||
            add_local(&closure_locals, capture_name->token) != 0)
            return compile_error(error, "remembered function capture setup failed");
        size_t entry = program->instruction_count;
        if (!emit_statements(body->child, program, &closure_locals, error)) return 0;
        int zero = bal_bytecode_add_constant(program, 0.0);
        if (zero < 0 || !bal_bytecode_emit(program, BAL_BC_CONSTANT, zero) ||
            !bal_bytecode_emit(program, BAL_BC_RETURN, 0))
            return compile_error(error, "remembered function return emission failed");
        int added = bal_bytecode_add_function(program, entry, program->instruction_count,
                                              0, closure_locals.count);
        if (added < 0 || (size_t)added != compiled_function_count + ri)
            return compile_error(error, "remembered function metadata allocation failed");
        program->functions[added].is_closure = 1;
    }

    char verify_error[128];
    if (!bal_bytecode_verify(program, verify_error, sizeof(verify_error)))
        return compile_error(error, verify_error);
    return 1;
}
