#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../compiler/lexer.c"
#include "../compiler/parser.c"
#include "../compiler/sql_runtime.c"
#include "../compiler/ast_runtime.c"
#undef malloc
#undef calloc
#undef realloc
#undef free

static size_t live_managed_allocations(void) {
    size_t count = 0;
    for (RuntimeAllocation *block = runtime_allocations; block; block = block->info.next)
        if (block->info.kind != RUNTIME_ALLOC_GENERIC) count++;
    return count;
}

int main(void) {
    const size_t iterations = 700;
    const char *prefix =
        "class Box {\n let value = 0\n}\n"
        "class Registry {\n static let values = [77]\n}\n"
        "function make_values() {\n let local = [33]\n return local\n}\n"
        "function build_payload() {\n"
        " let ticks = 0\n"
        " while ticks < 1200 {\n"
        "  let transient = [ticks]\n"
        "  ticks = ticks + 1\n"
        " }\n"
        " return [88]\n"
        "}\n"
        "class Constructed {\n let payload = build_payload()\n}\n"
        "class Holder {\n"
        " let data = [55]\n"
        " function churn() {\n"
        "  let ticks = 0\n"
        "  while ticks < 1250 {\n"
        "   let transient = [ticks]\n"
        "   ticks = ticks + 1\n"
        "  }\n"
        "  return this.data[0]\n"
        " }\n"
        "}\n"
        "function overwrite_then_collect() {\n"
        " protected_values = [456]\n"
        " let ticks = 0\n"
        " while ticks < 1300 {\n"
        "  let transient = [ticks]\n"
        "  ticks = ticks + 1\n"
        " }\n"
        " return 1\n"
        "}\n"
        "let returned = make_values()\n"
        "let protected_values = [123]\n"
        "overwrite_then_collect()\n"
        "let keep = [10, 20]\n"
        "let alias = keep\n"
        "let data = map()\n"
        "set(data, \"self\", data)\n"
        "let box = Box()\n"
        "box.value = data\n"
        "let scratch = [0]\n"
        "let temp = Box()\n"
        "let constructed = Constructed()\n"
        "let holder = Holder()\n"
        "let items = [1, 2, 3]\n"
        "let sum = 0\n"
        "for item in items {\n"
        " sum = sum + item\n"
        " items = [99]\n"
        " scratch = [item]\n"
        " temp = Box()\n"
        "}\n"
        "let range_count = 0\n"
        "for step in 1..1200 {\n"
        " range_count = range_count + 1\n"
        " scratch = [step]\n"
        " temp = Box()\n"
        "}\n"
        "let counter = 0\n"
        "while counter < 1400 {\n"
        " counter = counter + 1\n"
        " scratch = [counter]\n"
        " temp = Box()\n"
        "}\n";
    size_t capacity = strlen(prefix) + iterations * 40 + 128;
    char *source = malloc(capacity);
    if (!source) return 2;
    strcpy(source, prefix);
    for (size_t i = 0; i < iterations; i++) {
        char line[64];
        snprintf(line, sizeof(line), "scratch = [%zu, %zu]\ntemp = Box()\n", i, i + 1);
        if (strlen(source) + strlen(line) + 1 >= capacity) return 3;
        strcat(source, line);
    }
    strcat(source,
        "show(constructed.payload[0])\n"
        "show(holder.churn())\n"
        "show(protected_values[0])\n"
        "show(sum)\n"
        "show(range_count)\n"
        "show(counter)\n"
        "show(keep[1])\n"
        "show(returned[0])\n"
        "show(Registry.values[0])\n"
        "show(alias[0])\n"
        "show(get(data, \"self\") == data)\n"
        "show(is_object(temp))\n");

    BalTokenList tokens = {0};
    BalLexError lex_error = {0};
    BalParseError parse_error = {0};
    BalAstNode *root = NULL;
    bal_runtime_init();
    if (!bal_lex(source, &tokens, &lex_error) ||
        !bal_parse(&tokens, &root, &parse_error)) {
        fprintf(stderr, "GC test parse failure: lexer=%s parser=%s at %d:%d\n", lex_error.message, parse_error.message, parse_error.line, parse_error.column);
        free(source);
        bal_tokens_free(&tokens);
        bal_runtime_shutdown();
        return 4;
    }
    int ok = bal_execute_ast_session(root);
    size_t managed = live_managed_allocations();
    if (!ok || managed > 20 || ast_live_object_count > 4 ||
        ast_gc_root_count != 0 || ast_eval_depth != 0) {
        fprintf(stderr, "GC retained too much or leaked roots: managed=%zu objects=%lu roots=%d eval_depth=%d\n",
                managed, ast_live_object_count, ast_gc_root_count, ast_eval_depth);
        bal_ast_free(root);
        bal_tokens_free(&tokens);
        free(source);
        bal_runtime_shutdown();
        return 5;
    }
    bal_ast_free(root);
    bal_tokens_free(&tokens);
    free(source);
    bal_runtime_shutdown();
    puts("BAL runtime garbage collection test passed.");
    return 0;
}
