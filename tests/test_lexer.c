#include "../compiler/lexer.h"
#include <assert.h>
#include <string.h>
int main(void) {
    const char *source = "function square(x) {\n return x * x\n}\nlet y = square(4) # note\n";
    BalTokenList tokens;
    BalLexError error;
    assert(bal_lex(source, &tokens, &error));
    assert(tokens.count > 10);
    assert(tokens.items[0].type == BAL_T_FUNCTION);
    assert(tokens.items[1].type == BAL_T_IDENTIFIER);
    assert(tokens.items[tokens.count - 1].type == BAL_T_EOF);
    bal_tokens_free(&tokens);
    assert(!bal_lex("show(\"unfinished)", &tokens, &error));
    assert(strstr(error.message, "unterminated") != 0);
    assert(error.line == 1);
    return 0;
}
