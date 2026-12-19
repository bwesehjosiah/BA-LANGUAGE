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
    assert(bal_lex("switch value { case 1: show(1) default: show(0) }", &tokens, &error));
    BalTokenType expected[] = {BAL_T_SWITCH, BAL_T_IDENTIFIER, BAL_T_LEFT_BRACE,
        BAL_T_CASE, BAL_T_NUMBER, BAL_T_COLON, BAL_T_SHOW, BAL_T_LEFT_PAREN,
        BAL_T_NUMBER, BAL_T_RIGHT_PAREN, BAL_T_DEFAULT, BAL_T_COLON,
        BAL_T_SHOW, BAL_T_LEFT_PAREN, BAL_T_NUMBER, BAL_T_RIGHT_PAREN,
        BAL_T_RIGHT_BRACE, BAL_T_EOF};
    assert(tokens.count == sizeof(expected) / sizeof(expected[0]));
    for (size_t i = 0; i < tokens.count; i++) assert(tokens.items[i].type == expected[i]);
    bal_tokens_free(&tokens);
    return 0;
}
