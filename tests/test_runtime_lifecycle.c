#include <stdio.h>
#include "../compiler/lexer.c"
#include "../compiler/parser.c"
#include "../compiler/sql_runtime.c"
#include "../compiler/ast_runtime.c"

int main(void) {
    static const char source[] =
        "class Box {\n"
        "    let value = 0\n"
        "}\n"
        "function make_data(x) {\n"
        "    let values = [x, x + 1, x + 2]\n"
        "    let data = map()\n"
        "    set(data, \"value\", values[0])\n"
        "    return data\n"
        "}\n"
        "let box = Box()\n"
        "box.value = 42\n"
        "let result = make_data(box.value)\n"
        "show(get(result, \"value\"))\n";

    for (int iteration = 0; iteration < 40; iteration++) {
        BalTokenList tokens = {0};
        BalLexError lex_error = {0};
        BalParseError parse_error = {0};
        BalAstNode *root = NULL;

        bal_runtime_init();
        if (!bal_lex(source, &tokens, &lex_error)) {
            fprintf(stderr, "lifecycle lexer failure at %d:%d: %s\n",
                    lex_error.line, lex_error.column, lex_error.message);
            bal_runtime_shutdown();
            return 1;
        }
        if (!bal_parse(&tokens, &root, &parse_error)) {
            fprintf(stderr, "lifecycle parser failure at %d:%d: %s\n",
                    parse_error.line, parse_error.column, parse_error.message);
            bal_tokens_free(&tokens);
            bal_runtime_shutdown();
            return 1;
        }

        int ok = bal_execute_ast_session(root);
        bal_ast_free(root);
        bal_tokens_free(&tokens);
        bal_runtime_shutdown();
        if (!ok) return 1;
    }

    return 0;
}
