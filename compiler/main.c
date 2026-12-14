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

#define MAX_VARS 200
#define MAX_LINES 2000
#define LINE_SIZE 1024

typedef struct {
    char name[100];
    char value[512];
    int is_string;
} Variable;

Variable vars[MAX_VARS];
int var_count = 0;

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
    for (int i = start; i < end; i++) {
        char line[LINE_SIZE];

        snprintf(line, sizeof(line), "%s", lines[i]);

        char *command = trim(line);

        if (*command == '\0' || *command == '#')
            continue;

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

            while (evaluate_condition(condition)) {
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

/* Run BAL source file */
void run_file(const char *filename) {
    FILE *file = fopen(filename, "r");

    if (!file) {
        printf("BAL Error: Cannot open %s\n", filename);
        return;
    }

    char lines[MAX_LINES][LINE_SIZE];
    int count = 0;

    while (count < MAX_LINES &&
           fgets(lines[count], LINE_SIZE, file)) {
        count++;
    }

    fclose(file);

    execute_range(lines, 0, count);
}

/* Main */
int main(int argc, char *argv[]) {
    printf("==============================\n");
    printf("       BA LANGUAGE (BAL)\n");
    printf("       Created by Boi Achiver\n");
    printf("==============================\n");

    if (argc > 1) {
        run_file(argv[1]);
        return 0;
    }

    printf("Imagine. Code. Build. Achieve.\n");
    printf("Type help for commands.\n");

    char input[LINE_SIZE];

    while (1) {
        printf("BAL >>> ");

        if (!fgets(input, sizeof(input), stdin))
            break;

        char *command = trim(input);

        if (strcmp(command, "exit") == 0) {
            printf("Goodbye from BA LANGUAGE!\n");
            break;
        }

        if (strcmp(command, "help") == 0) {
            printf("\nBA LANGUAGE COMMANDS\n");
            printf("show(\"Hello World\")\n");
            printf("let age = 20\n");
            printf("show(age)\n");
            printf("exit\n\n");
            continue;
        }

        char lines[2][LINE_SIZE] = {{0}};

        snprintf(lines[0], LINE_SIZE, "%s", command);

        execute_range(lines, 0, 1);
    }

    return 0;
}
