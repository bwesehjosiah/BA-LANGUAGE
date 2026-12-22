/*
========================================
          BA LANGUAGE (BAL)
          Created by Boi Achiver
          Imagine. Code. Build. Achieve.
========================================
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "lexer.c"
#include "parser.c"
#include "sql_runtime.c"
#include "ast_runtime.c"
#include "bytecode.c"
#include "bytecode_compiler.c"

#define MAX_VARS 200
#define MAX_LINES 2000
#define LINE_SIZE 1024

typedef struct {
    char name[100];
    char value[512];
    int is_string;
} Variable;

typedef struct {
    char name[100];
    char params[10][100];
    int param_count;
    int body_start;
    int body_end;
} Function;

Variable vars[MAX_VARS];
int var_count = 0;
Function functions[100];
int function_count = 0;
char (*active_lines)[LINE_SIZE] = NULL;
int return_active = 0;
int return_depth = 0;
double return_value = 0;

char *expr;
int math_error = 0;

/* Remove whitespace */
char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;

    if (*s == '\0') return s;

    char *end = s + strlen(s) - 1;

    while (end > s && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }

    return s;
}

/* Find variable */
int find_var(const char *name) {
    for (int i = 0; i < var_count; i++) {
        if (strcmp(vars[i].name, name) == 0)
            return i;
    }

    return -1;
}

/* Save variable */
void set_var(char *name, char *value, int is_string) {
    name = trim(name);
    value = trim(value);

    int index = find_var(name);

    if (index == -1) {
        if (var_count >= MAX_VARS) {
            printf("BAL Error: Too many variables.\n");
            return;
        }

        index = var_count++;
        snprintf(vars[index].name,
                 sizeof(vars[index].name), "%s", name);
    }

    snprintf(vars[index].value,
             sizeof(vars[index].value), "%s", value);

    vars[index].is_string = is_string;
}

/* Expression parser */
void execute_range(char lines[][LINE_SIZE], int start, int end);
int find_block_end(char lines[][LINE_SIZE], int start, int end);
double evaluate_math(char *input);

int find_function(const char *name) {
    for (int i = 0; i < function_count; i++)
        if (strcmp(functions[i].name, name) == 0) return i;
    return -1;
}

void skip_spaces(void) {
    while (isspace((unsigned char)*expr)) expr++;
}

double expression(void);

double primary(void) {
    skip_spaces();

    if (*expr == '(') {
        expr++;
        double value = expression();
        skip_spaces();

        if (*expr == ')')
            expr++;
        else
            math_error = 1;

        return value;
    }

    if (isdigit((unsigned char)*expr) || *expr == '.') {
        char *end;
        double value = strtod(expr, &end);

        if (end == expr) {
            math_error = 1;
            return 0;
        }

        expr = end;
        return value;
    }

    if (isalpha((unsigned char)*expr) || *expr == '_') {
        char name[100];
        int i = 0;

        while (isalnum((unsigned char)*expr) || *expr == '_') {
            if (i < 99) name[i++] = *expr;
            expr++;
        }

        name[i] = '\0';
        skip_spaces();

        /* User-defined function call inside an expression. */
        if (*expr == '(') {
            expr++;
            char arguments[10][512];
            int argument_count = 0;
            int depth = 0;
            char argument[512];
            int used = 0;

            while (*expr && !math_error) {
                if (*expr == '(') {
                    depth++;
                    if (used < 511) argument[used++] = *expr;
                    expr++;
                } else if (*expr == ')') {
                    if (depth == 0) {
                        expr++;
                        if (used > 0 || argument_count > 0) {
                            argument[used] = '\0';
                            if (argument_count >= 10) { math_error = 1; return 0; }
                            snprintf(arguments[argument_count++], 512, "%s", trim(argument));
                        }
                        break;
                    }
                    depth--;
                    if (used < 511) argument[used++] = *expr;
                    expr++;
                } else if (*expr == ',' && depth == 0) {
                    argument[used] = '\0';
                    if (argument_count >= 10) { math_error = 1; return 0; }
                    snprintf(arguments[argument_count++], 512, "%s", trim(argument));
                    used = 0;
                    expr++;
                } else {
                    if (used < 511) argument[used++] = *expr;
                    expr++;
                }
            }

            if (math_error) return 0;
            int fn = find_function(name);
            if (fn < 0 || argument_count != functions[fn].param_count ||
                return_depth >= 16) {
                math_error = 1;
                return 0;
            }

            double values[10];
            char *saved_expr = expr;
            for (int a = 0; a < argument_count; a++) {
                values[a] = evaluate_math(arguments[a]);
                if (math_error) { expr = saved_expr; return 0; }
            }
            expr = saved_expr;

            Variable saved_vars[MAX_VARS];
            int saved_count = var_count;
            memcpy(saved_vars, vars, sizeof(vars));
            int previous_return_active = return_active;
            double previous_return_value = return_value;
            return_active = 0;
            return_value = 0;
            return_depth++;

            for (int a = 0; a < argument_count; a++) {
                char value[100];
                snprintf(value, sizeof(value), "%g", values[a]);
                set_var(functions[fn].params[a], value, 0);
            }

            execute_range(active_lines, functions[fn].body_start,
                          functions[fn].body_end);
            /* Function execution uses the same parser state; restore the
               caller's expression cursor before continuing its expression. */
            expr = saved_expr;

            double result = return_value;
            int did_return = return_active;
            return_depth--;
            memcpy(vars, saved_vars, sizeof(vars));
            var_count = saved_count;
            return_active = previous_return_active;
            return_value = previous_return_value;

            if (!did_return) {
                math_error = 1;
                return 0;
            }
            return result;
        }

        int index = find_var(name);

        if (index == -1 || vars[index].is_string) {
            math_error = 1;
            return 0;
        }

        return atof(vars[index].value);
    }

    math_error = 1;
    return 0;
}

double unary(void) {
    skip_spaces();

    if (*expr == '-') {
        expr++;
        return -unary();
    }

    if (*expr == '+') {
        expr++;
        return unary();
    }

    return primary();
}

double term(void) {
    double value = unary();

    while (!math_error) {
        skip_spaces();

        if (*expr == '*') {
            expr++;
            value *= unary();
        } else if (*expr == '/') {
            expr++;
            double divisor = unary();

            if (divisor == 0) {
                printf("BAL Error: Division by zero.\n");
                math_error = 1;
                return 0;
            }

            value /= divisor;
        } else {
            break;
        }
    }

    return value;
}

double expression(void) {
    double value = term();

    while (!math_error) {
        skip_spaces();

        if (*expr == '+') {
            expr++;
            value += term();
        } else if (*expr == '-') {
            expr++;
            value -= term();
        } else {
            break;
        }
    }

    return value;
}

double evaluate_math(char *input) {
    expr = input;
    math_error = 0;

    double result = expression();
    skip_spaces();

    if (*expr != '\0')
        math_error = 1;

    return result;
}

/* Register function declarations before executing top-level statements. */
void register_functions(char lines[][LINE_SIZE], int count) {
    function_count = 0;
    for (int i = 0; i < count && function_count < 100; i++) {
        char header[LINE_SIZE];
        snprintf(header, sizeof(header), "%s", trim(lines[i]));
        if (strncmp(header, "function ", 9) != 0) continue;

        char *open_paren = strchr(header, '(');
        char *close_paren = open_paren ? strchr(open_paren, ')') : NULL;
        char *open_brace = strchr(header, '{');
        if (!open_paren || !close_paren || !open_brace || close_paren > open_brace) {
            printf("BAL Error: Invalid function declaration on line %d.\n", i + 1);
            continue;
        }

        Function *fn = &functions[function_count];
        memset(fn, 0, sizeof(*fn));
        *open_paren = '\0';
        snprintf(fn->name, sizeof(fn->name), "%s", trim(header + 9));

        *close_paren = '\0';
        char params[512];
        snprintf(params, sizeof(params), "%s", trim(open_paren + 1));
        /* Parse comma-separated parameters without POSIX strtok_r so the
           compiler builds cleanly in strict C11 environments. */
        char *part = params;
        while (part && *part && fn->param_count < 10) {
            char *comma = strchr(part, ',');
            if (comma) *comma = '\0';

            char *parameter = trim(part);
            if (*parameter) {
                snprintf(fn->params[fn->param_count++], 100, "%s", parameter);
            }

            part = comma ? comma + 1 : NULL;
        }

        int block_end = find_block_end(lines, i, count);
        if (block_end < 0) {
            printf("BAL Error: Missing closing brace for function '%s'.\n", fn->name);
            continue;
        }
        fn->body_start = i + 1;
        fn->body_end = block_end;
        function_count++;
    }
}

/* Evaluate conditions without changing the original */
int evaluate_condition(char *condition) {
    char buffer[512];

    snprintf(buffer, sizeof(buffer), "%s", condition);

    char *operators[] = {"==", "!=", ">=", "<=", ">", "<"};

    for (int i = 0; i < 6; i++) {
        char *op = strstr(buffer, operators[i]);

        if (!op) continue;

        *op = '\0';

        char *left = trim(buffer);
        char *right = trim(op + strlen(operators[i]));

        double a = evaluate_math(left);

        if (math_error) return 0;

        double b = evaluate_math(right);

        if (math_error) return 0;

        switch (i) {
            case 0: return a == b;
            case 1: return a != b;
            case 2: return a >= b;
            case 3: return a <= b;
            case 4: return a > b;
            case 5: return a < b;
        }
    }

    printf("BAL Error: Invalid condition.\n");
    return 0;
}

/* Find matching closing brace */
int find_block_end(char lines[][LINE_SIZE], int start, int end) {
    int depth = 0;

    for (int i = start; i < end; i++) {
        for (int j = 0; lines[i][j]; j++) {
            if (lines[i][j] == '{') depth++;

            if (lines[i][j] == '}') {
                depth--;

                if (depth == 0)
                    return i;
            }
        }
    }

    return -1;
}

/* Display values */
void show_value(char *value) {
    value = trim(value);

    int length = strlen(value);

    if (length >= 2 &&
        ((value[0] == '"' && value[length - 1] == '"') ||
         (value[0] == '\'' && value[length - 1] == '\''))) {

        value[length - 1] = '\0';
        printf("%s\n", value + 1);
        return;
    }

    int index = find_var(value);

    if (index != -1) {
        printf("%s\n", vars[index].value);
        return;
    }

    double result = evaluate_math(value);

    if (!math_error)
        printf("%g\n", result);
    else
        printf("BAL Error: Unknown value: %s\n", value);
}

/* Execute program lines */
void execute_range(char lines[][LINE_SIZE], int start, int end) {
    for (int i = start; i < end && !return_active; i++) {
        char line[LINE_SIZE];

        snprintf(line, sizeof(line), "%s", lines[i]);

        char *command = trim(line);

        if (*command == '\0' || *command == '#')
            continue;

        /* FUNCTION DECLARATION: its body is executed only when called. */
        if (strncmp(command, "function ", 9) == 0) {
            int block_end = find_block_end(lines, i, end);
            if (block_end >= 0) i = block_end;
            continue;
        }

        /* RETURN */
        if (strncmp(command, "return ", 7) == 0) {
            if (return_depth == 0) {
                printf("BAL Error: return can only be used inside a function.\n");
                continue;
            }
            return_value = evaluate_math(trim(command + 7));
            if (!math_error) return_active = 1;
            else printf("BAL Error: Invalid return expression.\n");
            continue;
        }

        /* SHOW */
        if (strncmp(command, "show(", 5) == 0) {
            char *begin = strchr(command, '(');
            char *finish = strrchr(command, ')');

            if (!begin || !finish || finish <= begin) {
                printf("BAL Error: Invalid show statement.\n");
                continue;
            }

            *finish = '\0';
            show_value(begin + 1);
            continue;
        }

        /* IF */
        if (strncmp(command, "if ", 3) == 0) {
            char *open = strchr(command, '{');

            if (!open) {
                printf("BAL Error: Expected '{'.\n");
                continue;
            }

            *open = '\0';

            char condition[512];
            snprintf(condition, sizeof(condition), "%s",
                     trim(command + 3));

            int block_end = find_block_end(lines, i, end);

            if (block_end == -1) {
                printf("BAL Error: Missing closing brace.\n");
                return;
            }

            int result = evaluate_condition(condition);

            if (result)
                execute_range(lines, i + 1, block_end);

            if (return_active) {
                i = block_end;
                continue;
            }

            int next = block_end + 1;

            while (next < end && *trim(lines[next]) == '\0')
                next++;

            if (next < end &&
                strncmp(trim(lines[next]), "else", 4) == 0) {

                int else_end = find_block_end(lines, next, end);

                if (else_end == -1) {
                    printf("BAL Error: Missing else closing brace.\n");
                    return;
                }

                if (!result)
                    execute_range(lines, next + 1, else_end);

                i = else_end;
            } else {
                i = block_end;
            }

            continue;
        }

        /* WHILE */
        if (strncmp(command, "while ", 6) == 0) {
            char *open = strchr(command, '{');

            if (!open) {
                printf("BAL Error: Expected '{'.\n");
                continue;
            }

            *open = '\0';

            char condition[512];

            snprintf(condition, sizeof(condition), "%s",
                     trim(command + 6));

            int block_end = find_block_end(lines, i, end);

            if (block_end == -1) {
                printf("BAL Error: Missing closing brace.\n");
                return;
            }

            int safety = 0;

            while (!return_active && evaluate_condition(condition)) {
                if (++safety > 100000) {
                    printf("BAL Error: Loop limit exceeded.\n");
                    break;
                }

                execute_range(lines, i + 1, block_end);
            }

            i = block_end;
            continue;
        }

        /* LET */
        if (strncmp(command, "let ", 4) == 0) {
            char *assignment = strchr(command, '=');

            if (!assignment) {
                printf("BAL Error: Expected '='.\n");
                continue;
            }

            *assignment = '\0';

            char *name = trim(command + 4);
            char *value = trim(assignment + 1);

            int length = strlen(value);

            if (length >= 2 &&
                ((value[0] == '"' && value[length - 1] == '"') ||
                 (value[0] == '\'' && value[length - 1] == '\''))) {

                value[length - 1] = '\0';
                set_var(name, value + 1, 1);
            } else {
                double result = evaluate_math(value);

                if (!math_error) {
                    char number[100];

                    snprintf(number, sizeof(number), "%g", result);
                    set_var(name, number, 0);
                } else {
                    printf("BAL Error: Invalid variable value.\n");
                }
            }

            continue;
        }

        /* VARIABLE ASSIGNMENT */
        char *assignment = strchr(command, '=');

        if (assignment) {
            *assignment = '\0';

            char *name = trim(command);
            char *value = trim(assignment + 1);

            int index = find_var(name);

            if (index == -1) {
                printf("BAL Error: Unknown variable '%s'.\n", name);
                continue;
            }

            if (vars[index].is_string) {
                printf("BAL Error: Text assignment not supported yet.\n");
                continue;
            }

            double result = evaluate_math(value);

            if (!math_error) {
                char number[100];

                snprintf(number, sizeof(number), "%g", result);
                set_var(name, number, 0);
            } else {
                printf("BAL Error: Invalid assignment.\n");
            }

            continue;
        }

        printf("BAL Error: Unknown command: %s\n", command);
    }
}

static int bal_file_exit_status = 0;
static int bal_check_only = 0;

/* Run BAL source file */
void run_file(const char *filename) {
    bal_file_exit_status = 0;
    FILE *file = fopen(filename, "r");

    if (!file) {
        bal_file_exit_status = 1;
        printf("BAL Error: Cannot open %s\n", filename);
        return;
    }

    bal_runtime_init();

    char (*lines)[LINE_SIZE] = calloc(MAX_LINES, sizeof(*lines));
    if (!lines) {
        bal_file_exit_status = 1;
        printf("BAL Error: Not enough memory to load source file.\n");
        fclose(file);
        bal_runtime_shutdown();
        return;
    }
    int count = 0;
    char raw_line[LINE_SIZE];

    while (count < MAX_LINES && fgets(raw_line, sizeof(raw_line), file)) {
        char *inline_else = strstr(raw_line, "} else {");
        if (inline_else && count + 1 < MAX_LINES) {
            char else_line[LINE_SIZE];
            snprintf(else_line, sizeof(else_line), "%s", inline_else + 2);
            inline_else[1] = '\0';
            snprintf(lines[count++], LINE_SIZE, "%s", raw_line);
            snprintf(lines[count++], LINE_SIZE, "%s", else_line);
        } else {
            snprintf(lines[count++], LINE_SIZE, "%s", raw_line);
        }
    }

    fclose(file);

    /* Tokenize the whole source before execution. */
    size_t source_capacity = (size_t)count * LINE_SIZE + 1;
    char *source = calloc(source_capacity, 1);
    if (!source) {
        bal_file_exit_status = 1;
        printf("BAL Error: Not enough memory to tokenize source.\n");
        free(lines);
        bal_runtime_shutdown();
        return;
    }
    for (int n = 0; n < count; n++)
        strncat(source, lines[n], source_capacity - strlen(source) - 1);
    BalTokenList tokens;
    BalLexError lex_error = {0};
    if (!bal_lex(source, &tokens, &lex_error)) {
        bal_file_exit_status = 1;
        printf("BAL Lexer Error at %d:%d: %s\n",
               lex_error.line, lex_error.column, lex_error.message);
        free(source);
        free(lines);
        bal_runtime_shutdown();
        return;
    }
    BalAstNode *ast = NULL;
    BalParseError parse_error = {0};
    if (!bal_parse(&tokens, &ast, &parse_error)) {
        bal_file_exit_status = 1;
        printf("BAL Parser Error at %d:%d: %s\n",
               parse_error.line, parse_error.column, parse_error.message);
        bal_tokens_free(&tokens);
        free(source);
        free(lines);
        bal_runtime_shutdown();
        return;
    }
    if (bal_check_only) {
        puts("BAL_CHECK_OK");
        bal_ast_free(ast);
        bal_tokens_free(&tokens);
        free(source);
        free(lines);
        bal_runtime_shutdown();
        return;
    }
    /* Prefer verified bytecode for supported scripts. A compile-time rejection
       falls back to the mature AST runtime; errors after output never replay. */
    BalBytecode bytecode;
    BalBytecodeCompileError bytecode_error = {{0}};
    bal_bytecode_init(&bytecode);
    if (bal_bytecode_compile_program(ast, &bytecode, &bytecode_error)) {
        BalVmResult vm_result = {0};
        if (bal_vm_execute(&bytecode, &vm_result)) {
            bal_file_exit_status = 0;
        } else if (vm_result.output_count == 0 &&
                   strncmp(vm_result.error, "type error:", 11) != 0 &&
                   strncmp(vm_result.error, "typed array", 11) != 0 &&
                   strncmp(vm_result.error, "typed map", 9) != 0) {
            /* Retry bounded-pool failures before observable output, but never
               replay a deterministic type violation in the AST runtime. */
            bal_file_exit_status = bal_execute_ast_session(ast) ? 0 : 1;
        } else {
            fprintf(stderr, "BAL VM Runtime Error: %s\n",
                    vm_result.error[0] ? vm_result.error : "execution failed");
            bal_file_exit_status = 1;
        }
    } else {
        bal_file_exit_status = bal_execute_ast_session(ast) ? 0 : 1;
    }
    bal_ast_free(ast);
    bal_tokens_free(&tokens);
    free(source);
    free(lines);
    bal_runtime_shutdown();
}

/* Parse and execute one REPL submission using the persistent AST runtime. */
#define REPL_MAX_SUBMISSIONS 1024
static BalAstNode *repl_roots[REPL_MAX_SUBMISSIONS];
static char *repl_sources[REPL_MAX_SUBMISSIONS];
static int repl_submission_count;

static int repl_brace_balance(const char *s) {
    int depth = 0, quoted = 0, escaped = 0;
    for (size_t i = 0; s[i]; i++) {
        char c = s[i];
        if (quoted) {
            if (escaped) escaped = 0;
            else if (c == '\\') escaped = 1;
            else if (c == quoted) quoted = 0;
            continue;
        }
        if (c == '"' || c == '\'') { quoted = c; continue; }
        if (c == '#') break;
        if (c == '{') depth++;
        else if (c == '}') depth--;
    }
    return depth;
}

static void repl_execute_submission(const char *input) {
    if (repl_submission_count >= REPL_MAX_SUBMISSIONS) {
        fprintf(stderr, "BAL REPL Error: submission limit reached. Restart BAL.\n");
        return;
    }
    size_t length = strlen(input);
    char *source = malloc(length + 2);
    if (!source) { fprintf(stderr, "BAL REPL Error: out of memory.\n"); return; }
    memcpy(source, input, length);
    if (!length || source[length - 1] != '\n') source[length++] = '\n';
    source[length] = '\0';

    BalTokenList tokens;
    BalLexError lex_error = {0};
    if (!bal_lex(source, &tokens, &lex_error)) {
        fprintf(stderr, "BAL Lexer Error at %d:%d: %s\n",
                lex_error.line, lex_error.column, lex_error.message);
        free(source);
        return;
    }
    BalAstNode *ast = NULL;
    BalParseError parse_error = {0};
    if (!bal_parse(&tokens, &ast, &parse_error)) {
        fprintf(stderr, "BAL Parser Error at %d:%d: %s\n",
                parse_error.line, parse_error.column, parse_error.message);
        bal_tokens_free(&tokens);
        free(source);
        return;
    }
    bal_tokens_free(&tokens);
    /* Keep source and AST alive: registered functions refer to AST nodes. */
    repl_sources[repl_submission_count] = source;
    repl_roots[repl_submission_count] = ast;
    repl_submission_count++;
    bal_execute_ast_session(ast);
}

/* Interactive REPL uses exactly the same lexer, parser and AST runtime as files. */
int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "--check") == 0) {
        if (argc != 3) { fprintf(stderr, "Usage: bal --check <file.bal>\n"); return 2; }
        bal_check_only = 1;
        run_file(argv[2]);
        return bal_file_exit_status;
    }

    printf("==============================\n");
    printf("       BA LANGUAGE (BAL)\n");
    printf("       Created by Boi Achiver\n");
    printf("==============================\n");

    if (argc > 1) {
        run_file(argv[1]);
        return bal_file_exit_status;
    }

    printf("Imagine. Code. Build. Achieve.\n");
    printf("Type help for commands. Submit a blank line to cancel a block.\n");
    bal_runtime_init();

    char input[LINE_SIZE];
    char submission[LINE_SIZE * 64];
    size_t used = 0;
    int balance = 0;

    while (1) {
        printf(balance > 0 ? "... " : "BAL >>> ");
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) break;

        char *command = trim(input);
        if (balance == 0 && used == 0 && strcmp(command, "exit") == 0) {
            printf("Goodbye from BA LANGUAGE!\n");
            break;
        }
        if (balance == 0 && used == 0 && strcmp(command, "help") == 0) {
            printf("\nBA LANGUAGE REPL\n");
            printf("show(\"Hello World\")\nlet age = 20\nshow(age)\n");
            printf("Multi-line functions, if/else and while blocks are supported.\n");
            printf("Type exit to leave.\n\n");
            continue;
        }
        if (balance == 0 && used == 0 && *command == '\0') continue;
        if (balance > 0 && *command == '\0') {
            used = 0; balance = 0; submission[0] = '\0';
            printf("BAL: pending block cancelled.\n");
            continue;
        }

        size_t n = strlen(input);
        if (used + n + 2 >= sizeof(submission)) {
            fprintf(stderr, "BAL REPL Error: submission is too large.\n");
            used = 0; balance = 0;
            continue;
        }
        memcpy(submission + used, input, n);
        submission[used + n] = '\n';
        submission[used + n + 1] = '\0';
        used += n + 1;
        balance += repl_brace_balance(input);
        if (balance < 0) {
            fprintf(stderr, "BAL REPL Error: unexpected closing brace.\n");
            used = 0; balance = 0;
            continue;
        }
        if (balance > 0) continue;

        repl_execute_submission(submission);
        used = 0;
        submission[0] = '\0';
    }

    for (int i = 0; i < repl_submission_count; i++) {
        bal_ast_free(repl_roots[i]);
        free(repl_sources[i]);
    }
    bal_runtime_shutdown();
    return 0;
}
