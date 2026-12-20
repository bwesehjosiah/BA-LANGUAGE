#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int add_token(BalTokenList *l,BalTokenType t,const char *s,size_t n,int ln,int col){
 if(l->count==l->capacity){size_t cap=l->capacity?l->capacity*2:128;BalToken *p=realloc(l->items,cap*sizeof(*p));if(!p)return 0;l->items=p;l->capacity=cap;}
 l->items[l->count++]=(BalToken){t,s,n,ln,col};return 1;
}
const char *bal_token_name(BalTokenType t){
 static const char *n[]={"end of file","newline","identifier","number","string","let","show","if","else","while","for","in","function","return","+","-","*","/","=","==","!=",">",">=","<","<=","(",")","{","}",",","[","]","..","break","continue","try","catch","import","class",".","public","private","protected","static","interface","abstract","implements","enum","switch","case","default",":","=>"};
 return (size_t)t<sizeof(n)/sizeof(n[0])?n[t]:"unknown token";
}
static BalTokenType keyword(const char *s,size_t n){
 struct K{const char *s;BalTokenType t;};static const struct K k[]={{"let",BAL_T_LET},{"show",BAL_T_SHOW},{"if",BAL_T_IF},{"else",BAL_T_ELSE},{"while",BAL_T_WHILE},{"for",BAL_T_FOR},{"in",BAL_T_IN},{"function",BAL_T_FUNCTION},{"return",BAL_T_RETURN},{"break",BAL_T_BREAK},{"continue",BAL_T_CONTINUE},{"try",BAL_T_TRY},{"catch",BAL_T_CATCH},{"import",BAL_T_IMPORT},{"class",BAL_T_CLASS},{"public",BAL_T_PUBLIC},{"private",BAL_T_PRIVATE},{"protected",BAL_T_PROTECTED},{"static",BAL_T_STATIC},{"interface",BAL_T_INTERFACE},{"abstract",BAL_T_ABSTRACT},{"implements",BAL_T_IMPLEMENTS},{"enum",BAL_T_ENUM},{"switch",BAL_T_SWITCH},{"case",BAL_T_CASE},{"default",BAL_T_DEFAULT}};
 for(size_t i=0;i<sizeof(k)/sizeof(k[0]);i++)if(strlen(k[i].s)==n&&!strncmp(s,k[i].s,n))return k[i].t;
 return BAL_T_IDENTIFIER;
}
void bal_tokens_free(BalTokenList *l){if(l){free(l->items);l->items=NULL;l->count=l->capacity=0;}}
int bal_lex(const char *src,BalTokenList *out,BalLexError *e){
 if(!src||!out)return 0;memset(out,0,sizeof(*out));if(e)memset(e,0,sizeof(*e));int ln=1,col=1;const char *p=src;
 while(*p){
  if(*p==' '||*p=='\t'||*p=='\r'){p++;col++;continue;}
  if(*p=='\n'){if(!add_token(out,BAL_T_NEWLINE,p,1,ln,col))goto oom;p++;ln++;col=1;continue;}
  if(*p=='#'){while(*p&&*p!='\n'){p++;col++;}continue;}
  const char *s=p;int sc=col;BalTokenType t;
  if(p[0]=='.'&&p[1]=='.'){p+=2;col+=2;t=BAL_T_RANGE;}
  else if(isalpha((unsigned char)*p)||*p=='_'){do{p++;col++;}while(isalnum((unsigned char)*p)||*p=='_');t=keyword(s,(size_t)(p-s));}
  else if(isdigit((unsigned char)*p)||(*p=='.'&&isdigit((unsigned char)p[1]))){int dot=0;while(isdigit((unsigned char)*p)||(*p=='.'&&!dot&&p[1]!='.')){if(*p=='.')dot=1;p++;col++;}t=BAL_T_NUMBER;}
  else if(*p=='"'||*p=='\''){char q=*p++;col++;int closed=0;while(*p){if(*p=='\\'&&p[1]){p+=2;col+=2;continue;}if(*p==q){p++;col++;closed=1;break;}if(*p=='\n')break;p++;col++;}if(!closed){if(e){e->line=ln;e->column=sc;strcpy(e->message,"unterminated string literal");}bal_tokens_free(out);return 0;}t=BAL_T_STRING;}
  else{switch(*p){
   case '+':t=BAL_T_PLUS;break;case '-':t=BAL_T_MINUS;break;case '*':t=BAL_T_STAR;break;case '/':t=BAL_T_SLASH;break;
   case '(':t=BAL_T_LEFT_PAREN;break;case ')':t=BAL_T_RIGHT_PAREN;break;case '{':t=BAL_T_LEFT_BRACE;break;case '}':t=BAL_T_RIGHT_BRACE;break;case ',':t=BAL_T_COMMA;break;case ':':t=BAL_T_COLON;break;case '.':t=BAL_T_DOT;break;case '[':t=BAL_T_LEFT_BRACKET;break;case ']':t=BAL_T_RIGHT_BRACKET;break;
   case '=':if(p[1]=='='){t=BAL_T_EQUAL;p++;col++;}else if(p[1]=='>'){t=BAL_T_ARROW;p++;col++;}else t=BAL_T_ASSIGN;break;
   case '!':if(p[1]=='='){t=BAL_T_NOT_EQUAL;p++;col++;}else goto invalid;break;
   case '>':if(p[1]=='='){t=BAL_T_GREATER_EQUAL;p++;col++;}else t=BAL_T_GREATER;break;
   case '<':if(p[1]=='='){t=BAL_T_LESS_EQUAL;p++;col++;}else t=BAL_T_LESS;break;
   default:goto invalid;
  }p++;col++;}
  if(!add_token(out,t,s,(size_t)(p-s),ln,sc))goto oom;
 }
 if(!add_token(out,BAL_T_EOF,p,0,ln,col))goto oom;return 1;
invalid:if(e){e->line=ln;e->column=col;snprintf(e->message,sizeof(e->message),"unexpected character '%c'",*p);}bal_tokens_free(out);return 0;
oom:if(e){e->line=ln;e->column=col;strcpy(e->message,"out of memory while creating tokens");}bal_tokens_free(out);return 0;
}