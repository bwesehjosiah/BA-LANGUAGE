#include "../compiler/lexer.h"
#include "../compiler/parser.h"
#include <stdio.h>
#include <string.h>
static int check(const char *src,int expected){BalTokenList t;BalLexError le;BalParseError pe;BalAstNode*root=NULL;if(!bal_lex(src,&t,&le)){fprintf(stderr,"lexer: %s\n",le.message);return 0;}int ok=bal_parse(&t,&root,&pe);if(ok!=expected){fprintf(stderr,"parse mismatch at %d:%d: %s\n",pe.line,pe.column,pe.message);bal_ast_free(root);bal_tokens_free(&t);return 0;}bal_ast_free(root);bal_tokens_free(&t);return 1;}
int main(void){
 const char *valid=
 "function square(n) {\n"
 " return n * n\n"
 "}\n"
 "let value = square(4) + 2 * 3\n"
 "show(value)\n"
 "if value >= 22 {\n"
 " show(\"yes\")\n"
 "} else {\n"
 " show('no')\n"
 "}\n"
 "while value > 0 {\n"
 " value = value - 1\n"
 "}\n";
 if(!check(valid,1))return 1;
 if(!check("name = \"Josiah\"\nrepeat 3 {\n show(name)\n}\n",1))return 1;
 if(!check("counter = remember count = 0 {\n count = count + 1\n return count\n}\nshow(counter())\n",1))return 1;
 if(!check("function square(n) => n * n\nshow(square(5))\n",1))return 1;
 if(!check("function broken(n) => n +\n",0))return 1;
 if(!check("let = 4\n",0))return 1;
 if(!check("show(1 + )\n",0))return 1;
 if(!check("if 1 > 0 {\n show(1)\n",0))return 1;
 if(!check("switch value {\n case 1: show(1)\n case 2: show(2)\n default: show(0)\n}\n",1))return 1;
 if(!check("switch value {\n default: show(0)\n default: show(1)\n}\n",0))return 1;
 if(!check("switch value {\n case 1 show(1)\n}\n",0))return 1;
 puts("BAL parser tests passed.");
 return 0;
}
