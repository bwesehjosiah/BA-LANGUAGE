#include "parser.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef struct { const BalTokenList *t; size_t pos; BalParseError *e; int failed; int in_interface; int allow_abstract; char generic_types[8][32]; size_t generic_count; } Parser;
static BalToken *cur(Parser*p){return &p->t->items[p->pos];}
static BalToken *prev(Parser*p){return &p->t->items[p->pos?p->pos-1:0];}
static int is(Parser*p,BalTokenType t){return cur(p)->type==t;}
static int is_word(Parser*p,const char*word){return is(p,BAL_T_IDENTIFIER)&&cur(p)->length==strlen(word)&&!memcmp(cur(p)->start,word,strlen(word));}
static int take(Parser*p,BalTokenType t){if(is(p,t)){p->pos++;return 1;}return 0;}
static void fail(Parser*p,const char*m){if(!p->failed&&p->e){p->e->line=cur(p)->line;p->e->column=cur(p)->column;snprintf(p->e->message,sizeof(p->e->message),"%s (found %s)",m,bal_token_name(cur(p)->type));}p->failed=1;}
static BalAstNode *node(BalNodeKind k,BalToken tok){BalAstNode*n=calloc(1,sizeof(*n));if(n){n->kind=k;n->token=tok;}return n;}
static void append(BalAstNode*p,BalAstNode*c){if(!p||!c)return;if(!p->child)p->child=c;else{BalAstNode*x=p->child;while(x->next)x=x->next;x->next=c;}}
void bal_ast_free(BalAstNode*n){while(n){BalAstNode*x=n->next;bal_ast_free(n->child);free(n);n=x;}}
static void separators(Parser*p){while(take(p,BAL_T_NEWLINE));}
static int parse_type_name(Parser *p, char *out, size_t capacity, size_t *used) {
    if (!is(p, BAL_T_IDENTIFIER) || !cur(p)->length) return 0;
    size_t n = cur(p)->length;
    if (*used + n >= capacity) return 0;
    memcpy(out + *used, cur(p)->start, n); *used += n; p->pos++;
    if (take(p, BAL_T_LESS)) {
        if (*used + 1 >= capacity) return 0;
        out[(*used)++] = '<';
        if (!parse_type_name(p, out, capacity, used)) return 0;
        if (take(p, BAL_T_COMMA)) {
            if (*used + 1 >= capacity) return 0;
            out[(*used)++] = ',';
            if (!parse_type_name(p, out, capacity, used)) return 0;
        }
        if (!take(p, BAL_T_GREATER) || *used + 1 >= capacity) return 0;
        out[(*used)++] = '>';
    }
    return 1;
}
static void normalize_generic_type(Parser *p, char *type, size_t capacity) {
    if (!p->generic_count || !type[0]) return;
    char result[100]; size_t w = 0, n = strlen(type);
    for (size_t i = 0; i < n;) {
        int matched = 0;
        for (size_t g = 0; g < p->generic_count; ++g) {
            size_t gl = strlen(p->generic_types[g]);
            if (gl && i + gl <= n && strncmp(type + i, p->generic_types[g], gl) == 0 &&
                (i == 0 || !(type[i-1] == '_' || (type[i-1] >= 'a' && type[i-1] <= 'z') || (type[i-1] >= 'A' && type[i-1] <= 'Z') || (type[i-1] >= '0' && type[i-1] <= '9'))) &&
                (i + gl == n || !(type[i+gl] == '_' || (type[i+gl] >= 'a' && type[i+gl] <= 'z') || (type[i+gl] >= 'A' && type[i+gl] <= 'Z') || (type[i+gl] >= '0' && type[i+gl] <= '9')))) {
                if (w + gl + 1 >= sizeof(result)) return;
                result[w++] = '$'; memcpy(result + w, p->generic_types[g], gl); w += gl; i += gl; matched = 1; break;
            }
        }
        if (!matched) { if (w + 1 >= sizeof(result)) return; result[w++] = type[i++]; }
    }
    result[w] = 0; snprintf(type, capacity, "%s", result);
}
static int parse_type_annotation(Parser *p, char *out, size_t capacity) {
    size_t used = 0;
    if (is(p, BAL_T_FUNCTION)) {
        if (capacity < 9) return 0;
        memcpy(out, "function", 9); p->pos++;
        return 1;
    }
    if (!parse_type_name(p, out, capacity, &used)) return 0;
    out[used] = 0;
    normalize_generic_type(p, out, capacity);
    return 1;
}
static int looks_like_generic_call(Parser *p) {
    if (!is(p, BAL_T_LESS)) return 0;
    unsigned depth = 0;
    for (size_t i = p->pos; i < p->t->count; ++i) {
        BalTokenType type = p->t->items[i].type;
        if (type == BAL_T_LESS) depth++;
        else if (type == BAL_T_GREATER) {
            if (!depth || --depth == 0)
                return i + 1 < p->t->count && p->t->items[i + 1].type == BAL_T_LEFT_PAREN;
        } else if (type == BAL_T_EOF || type == BAL_T_NEWLINE) return 0;
    }
    return 0;
}
static int looks_like_generic_call_after_identifier(Parser *p) {
    if (!is(p, BAL_T_IDENTIFIER) || p->pos + 1 >= p->t->count) return 0;
    Parser look = *p;
    look.pos++;
    return looks_like_generic_call(&look);
}
static BalAstNode *parse_expr(Parser*p);
static BalAstNode *parse_block(Parser*p);
static BalAstNode *parse_primary(Parser*p){
 BalToken tok=*cur(p);BalAstNode*n=NULL;
 if(take(p,BAL_T_NUMBER))return node(BAL_N_NUMBER,tok);
 if(take(p,BAL_T_STRING))return node(BAL_N_STRING,tok);
 if(is_word(p,"remember")){p->pos++;
  n=node(BAL_N_REMEMBER,tok);
  if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected captured variable name after remember");bal_ast_free(n);return NULL;}
  append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;
  if(!take(p,BAL_T_ASSIGN)){fail(p,"expected '=' after captured variable name");bal_ast_free(n);return NULL;}
  BalAstNode *initial=parse_expr(p);if(!initial){bal_ast_free(n);return NULL;}append(n,initial);
  separators(p);BalAstNode *body=parse_block(p);if(!body){bal_ast_free(n);return NULL;}append(n,body);return n;
 }
 if(take(p,BAL_T_IDENTIFIER)){
  n=node(BAL_N_IDENTIFIER,tok);if(!n)return NULL;
  char explicit_types[100] = {0}; size_t explicit_used = 0; size_t explicit_count = 0;
  if (looks_like_generic_call(p)) {
   take(p, BAL_T_LESS);
   do {
    char type[100] = {0}; size_t type_used = 0;
    if (!parse_type_name(p, type, sizeof(type), &type_used) || explicit_count >= 8) { fail(p, "invalid explicit generic type argument"); bal_ast_free(n); return NULL; }
    if (explicit_used && explicit_used + 1 >= sizeof(explicit_types)) { fail(p, "explicit generic type arguments are too long"); bal_ast_free(n); return NULL; }
    if (explicit_used) explicit_types[explicit_used++] = ',';
    if (explicit_used + type_used >= sizeof(explicit_types)) { fail(p, "explicit generic type arguments are too long"); bal_ast_free(n); return NULL; }
    memcpy(explicit_types + explicit_used, type, type_used); explicit_used += type_used; explicit_count++;
   } while (take(p, BAL_T_COMMA));
   if (!take(p, BAL_T_GREATER)) { fail(p, "expected '>' after explicit generic type arguments"); bal_ast_free(n); return NULL; }
   explicit_types[explicit_used] = 0;
  }
  if(take(p,BAL_T_LEFT_PAREN)){BalAstNode*a=node(BAL_N_ARGUMENTS,tok);if(!a){bal_ast_free(n);return NULL;}separators(p);
   if(!is(p,BAL_T_RIGHT_PAREN)){do{BalAstNode*v=parse_expr(p);if(!v){bal_ast_free(n);bal_ast_free(a);return NULL;}append(a,v);separators(p);}while(take(p,BAL_T_COMMA));}
   if(!take(p,BAL_T_RIGHT_PAREN)){fail(p,"expected ')' after arguments");bal_ast_free(n);bal_ast_free(a);return NULL;}
   BalAstNode*c=node(BAL_N_CALL,tok);if(!c){bal_ast_free(n);bal_ast_free(a);return NULL;} if (explicit_count) snprintf(c->declared_type, sizeof(c->declared_type), "%s", explicit_types); append(c,n);append(c,a);n=c;
  }
  for(;;){
   if(take(p,BAL_T_DOT)){
    if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected property name after '.'");bal_ast_free(n);return NULL;}
    BalToken method_token=*cur(p);BalAstNode *receiver=n;BalAstNode *method=node(BAL_N_IDENTIFIER,method_token);p->pos++;
    if(take(p,BAL_T_LEFT_PAREN)){
     BalAstNode *args=node(BAL_N_ARGUMENTS,method_token);if(!args){bal_ast_free(receiver);bal_ast_free(method);return NULL;}separators(p);
     if(!is(p,BAL_T_RIGHT_PAREN)){do{BalAstNode *arg=parse_expr(p);if(!arg){bal_ast_free(receiver);bal_ast_free(method);bal_ast_free(args);return NULL;}append(args,arg);separators(p);}while(take(p,BAL_T_COMMA));}
     if(!take(p,BAL_T_RIGHT_PAREN)){fail(p,"expected ')' after method arguments");bal_ast_free(receiver);bal_ast_free(method);bal_ast_free(args);return NULL;}
     n=node(BAL_N_METHOD_CALL,method_token);append(n,receiver);append(n,method);append(n,args);
    }else{n=node(BAL_N_MEMBER,method_token);append(n,receiver);append(n,method);}
    continue;
   }
   if(take(p,BAL_T_LEFT_BRACKET)){
    BalAstNode *idx=node(BAL_N_INDEX,tok);BalAstNode *sub=parse_expr(p);
    if(!sub||!take(p,BAL_T_RIGHT_BRACKET)){fail(p,"expected ']' after array index");bal_ast_free(n);bal_ast_free(idx);bal_ast_free(sub);return NULL;}
    append(idx,n);append(idx,sub);n=idx;continue;
   }
   break;
  }
  return n;
 }
 if(take(p,BAL_T_LEFT_BRACKET)){
  BalAstNode *arr=node(BAL_N_ARRAY,tok);if(!arr)return NULL;separators(p);
  if(!is(p,BAL_T_RIGHT_BRACKET)){
   do{BalAstNode *v=parse_expr(p);if(!v){bal_ast_free(arr);return NULL;}append(arr,v);separators(p);}while(take(p,BAL_T_COMMA));
  }
  if(!take(p,BAL_T_RIGHT_BRACKET)){fail(p,"expected ']' after array elements");bal_ast_free(arr);return NULL;}
  return arr;
 }

 if(take(p,BAL_T_LEFT_PAREN)){n=parse_expr(p);if(!take(p,BAL_T_RIGHT_PAREN)){fail(p,"expected ')'");bal_ast_free(n);return NULL;}return n;}
 fail(p,"expected an expression");return NULL;
}
static BalAstNode *parse_unary(Parser*p){BalToken tok=*cur(p);if(take(p,BAL_T_MINUS)||take(p,BAL_T_PLUS)){BalAstNode*n=node(BAL_N_UNARY,tok);BalAstNode*x=parse_unary(p);if(!n||!x){bal_ast_free(n);bal_ast_free(x);return NULL;}append(n,x);return n;}return parse_primary(p);}
static BalAstNode *binary(BalAstNode*left,BalToken op,BalAstNode*right){BalAstNode*n=node(BAL_N_BINARY,op);if(!n){bal_ast_free(left);bal_ast_free(right);return NULL;}append(n,left);append(n,right);return n;}
static BalAstNode *parse_mul(Parser*p){BalAstNode*l=parse_unary(p);while(l&&!p->failed&&(is(p,BAL_T_STAR)||is(p,BAL_T_SLASH))){BalToken o=*cur(p);p->pos++;BalAstNode*r=parse_unary(p);if(!r){bal_ast_free(l);return NULL;}l=binary(l,o,r);}return l;}
static BalAstNode *parse_add(Parser*p){BalAstNode*l=parse_mul(p);while(l&&!p->failed&&(is(p,BAL_T_PLUS)||is(p,BAL_T_MINUS))){BalToken o=*cur(p);p->pos++;BalAstNode*r=parse_mul(p);if(!r){bal_ast_free(l);return NULL;}l=binary(l,o,r);}return l;}
static BalAstNode *parse_expr(Parser*p){BalAstNode*l=parse_add(p);if(l&&take(p,BAL_T_RANGE)){BalToken o=*prev(p);BalAstNode*r=parse_add(p);if(!r){bal_ast_free(l);return NULL;}BalAstNode*n=node(BAL_N_RANGE,o);if(!n){bal_ast_free(l);bal_ast_free(r);return NULL;}append(n,l);append(n,r);l=n;}if(l&&(is(p,BAL_T_EQUAL)||is(p,BAL_T_NOT_EQUAL)||is(p,BAL_T_GREATER)||is(p,BAL_T_GREATER_EQUAL)||is(p,BAL_T_LESS)||is(p,BAL_T_LESS_EQUAL))){BalToken o=*cur(p);p->pos++;BalAstNode*r=parse_add(p);if(!r){bal_ast_free(l);return NULL;}l=binary(l,o,r);}return l;}
static BalAstNode *parse_statement(Parser*p){
 separators(p);BalToken tok=*cur(p);BalAstNode*n=NULL,*a=NULL;
 if(take(p,BAL_T_STATIC)){BalAstNode *member=parse_statement(p);if(!member)return NULL;if(member->kind!=BAL_N_LET&&member->kind!=BAL_N_FUNCTION){fail(p,"static can only modify a class field or function");bal_ast_free(member);return NULL;}member->is_static=1;return member;}
 if(is(p,BAL_T_PUBLIC)||is(p,BAL_T_PRIVATE)||is(p,BAL_T_PROTECTED)){
  int visibility=is(p,BAL_T_PRIVATE)?1:(is(p,BAL_T_PROTECTED)?2:0);p->pos++;
  BalAstNode *member=parse_statement(p);
  if(!member)return NULL;
  if(member->kind!=BAL_N_LET&&member->kind!=BAL_N_FUNCTION){fail(p,"public/private/protected can only modify a field or function");bal_ast_free(member);return NULL;}
  member->visibility=visibility;return member;
 }
 if(take(p,BAL_T_LET)){n=node(BAL_N_LET,tok);if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected variable name after let");goto bad;}append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;if(take(p,BAL_T_COLON)){if(!parse_type_annotation(p,n->declared_type,sizeof(n->declared_type))){fail(p,"expected valid type annotation after colon");goto bad;}}if(!take(p,BAL_T_ASSIGN)){fail(p,"expected '=' in variable declaration");goto bad;}a=parse_expr(p);if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_SHOW)){n=node(BAL_N_SHOW,tok);if(!take(p,BAL_T_LEFT_PAREN)){fail(p,"expected '(' after show");goto bad;}a=parse_expr(p);if(!a)goto bad;append(n,a);a=NULL;if(!take(p,BAL_T_RIGHT_PAREN)){fail(p,"expected ')' after show expression");goto bad;}return n;}
 if(take(p,BAL_T_RETURN)){n=node(BAL_N_RETURN,tok);a=parse_expr(p);if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_IMPORT)){n=node(BAL_N_IMPORT,tok);if(!is(p,BAL_T_STRING)){fail(p,"expected a quoted module path after import");goto bad;}append(n,node(BAL_N_STRING,*cur(p)));p->pos++;return n;}
 if(is(p,BAL_T_CLASS)||(is(p,BAL_T_ABSTRACT)&&p->pos+1<p->t->count&&p->t->items[p->pos+1].type==BAL_T_CLASS)){
  int is_abstract=take(p,BAL_T_ABSTRACT);
  if(!take(p,BAL_T_CLASS)){fail(p,"expected class after abstract");goto bad;}
  n=node(BAL_N_CLASS,tok);n->is_abstract=is_abstract;
  if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected class name");goto bad;}
  append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;
  BalAstNode *parent=NULL,*interfaces=node(BAL_N_INTERFACES,tok);
  if(is(p,BAL_T_IDENTIFIER)&&cur(p)->length==7&&!memcmp(cur(p)->start,"extends",7)){p->pos++;if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected parent class name");goto bad;}parent=node(BAL_N_IDENTIFIER,*cur(p));p->pos++;}
  append(n,parent);
  if(take(p,BAL_T_IMPLEMENTS)){if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected interface name");goto bad;}append(interfaces,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;while(take(p,BAL_T_COMMA)){if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected interface name after comma");goto bad;}append(interfaces,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;}}
  append(n,interfaces);separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);return n;
 }

 if(take(p,BAL_T_ENUM)){
  n=node(BAL_N_ENUM,tok);
  if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected enum name");goto bad;}
  append(n,node(BAL_N_IDENTIFIER,*cur(p)));
  p->pos++;

  if(!take(p,BAL_T_LEFT_BRACE)){
   fail(p,"expected '{' after enum name");goto bad;
  }

  BalAstNode *members=node(BAL_N_BLOCK,tok);
  if(!members)goto bad;
  append(n,members);
  separators(p);

  while(!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_EOF)&&!p->failed){
   if(!is(p,BAL_T_IDENTIFIER)){
    fail(p,"expected enum member name");goto bad;
   }

   append(members,node(BAL_N_IDENTIFIER,*cur(p)));
   p->pos++;

   if(take(p,BAL_T_COMMA)){
    separators(p);
    continue;
   }

   if(is(p,BAL_T_NEWLINE)){
    separators(p);
   }else if(!is(p,BAL_T_RIGHT_BRACE)){
    fail(p,"expected a newline, comma, or '}' after enum member");
    goto bad;
   }
  }

  if(!take(p,BAL_T_RIGHT_BRACE)){
   fail(p,"expected '}' to close enum declaration");goto bad;
  }

  if(!members->child){
   fail(p,"enum must declare at least one member");goto bad;
  }

  return n;
 }
 if(take(p,BAL_T_SWITCH)){
  n=node(BAL_N_SWITCH,tok);
  a=parse_expr(p);if(!a)goto bad;append(n,a);a=NULL;
  separators(p);
  if(!take(p,BAL_T_LEFT_BRACE)){fail(p,"expected '{' after switch expression");goto bad;}
  int saw_default=0;
  separators(p);
  while(!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_EOF)&&!p->failed){
   BalAstNode *arm=NULL,*body=NULL;
   if(take(p,BAL_T_CASE)){
    BalToken arm_token=*prev(p);
    arm=node(BAL_N_CASE,arm_token);
    a=parse_expr(p);if(!a){bal_ast_free(arm);goto bad;}append(arm,a);a=NULL;
    if(!take(p,BAL_T_COLON)){fail(p,"expected ':' after case expression");bal_ast_free(arm);goto bad;}
   }else if(take(p,BAL_T_DEFAULT)){
    if(saw_default){fail(p,"switch can contain only one default case");goto bad;}
    saw_default=1;
    arm=node(BAL_N_DEFAULT,*prev(p));
    if(!take(p,BAL_T_COLON)){fail(p,"expected ':' after default");bal_ast_free(arm);goto bad;}
   }else{fail(p,"expected case, default, or '}' in switch");goto bad;}
   body=node(BAL_N_BLOCK,arm->token);if(!body){bal_ast_free(arm);goto bad;}
   separators(p);
   while(!is(p,BAL_T_CASE)&&!is(p,BAL_T_DEFAULT)&&!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_EOF)&&!p->failed){
    size_t before=p->pos;
    BalAstNode *statement=parse_statement(p);
    if(!statement){bal_ast_free(arm);bal_ast_free(body);goto bad;}
    append(body,statement);
    if(before==p->pos){fail(p,"parser made no progress in switch case");bal_ast_free(arm);bal_ast_free(body);goto bad;}
    if(!is(p,BAL_T_CASE)&&!is(p,BAL_T_DEFAULT)&&!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_NEWLINE)&&!is(p,BAL_T_EOF)){
     fail(p,"expected a newline before the next switch case");bal_ast_free(arm);bal_ast_free(body);goto bad;
    }
    separators(p);
   }
   append(arm,body);append(n,arm);
  }
  if(!take(p,BAL_T_RIGHT_BRACE)){fail(p,"expected '}' to close switch");goto bad;}
  return n;
 }
 if(take(p,BAL_T_INTERFACE)){n=node(BAL_N_INTERFACE,tok);if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected interface name");goto bad;}append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;separators(p);int was=p->in_interface;p->in_interface=1;a=parse_block(p);p->in_interface=was;if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_TRY)){n=node(BAL_N_TRY_CATCH,tok);separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);separators(p);if(!take(p,BAL_T_CATCH)){fail(p,"expected catch after try block");goto bad;}if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected error variable after catch");goto bad;}append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_BREAK))return node(BAL_N_BREAK,tok);
 if(take(p,BAL_T_CONTINUE))return node(BAL_N_CONTINUE,tok);
 if(take(p,BAL_T_IF)){n=node(BAL_N_IF,tok);a=parse_expr(p);if(!a)goto bad;append(n,a);a=NULL;separators(p);BalAstNode*b=parse_block(p);if(!b)goto bad;append(n,b);{size_t saved=p->pos;separators(p);if(take(p,BAL_T_ELSE)){separators(p);b=parse_block(p);if(!b)goto bad;append(n,b);}else p->pos=saved;}return n;}
 if(is_word(p,"repeat")){p->pos++;
  n=node(BAL_N_REPEAT,tok);a=parse_expr(p);if(!a)goto bad;append(n,a);separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);return n;
 }
 if(take(p,BAL_T_WHILE)){n=node(BAL_N_WHILE,tok);a=parse_expr(p);if(!a)goto bad;append(n,a);a=NULL;separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_FOR)){n=node(BAL_N_FOR,tok);if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected loop variable after for");goto bad;}append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;if(!take(p,BAL_T_IN)){fail(p,"expected 'in' after loop variable");goto bad;}a=parse_expr(p);if(!a)goto bad;append(n,a);separators(p);a=parse_block(p);if(!a)goto bad;append(n,a);return n;}
 if(take(p,BAL_T_ABSTRACT)){int was=p->allow_abstract;p->allow_abstract=1;BalAstNode *method=parse_statement(p);p->allow_abstract=was;if(!method||method->kind!=BAL_N_FUNCTION){fail(p,"abstract can only modify a method");bal_ast_free(method);goto bad;}method->is_abstract=1;return method;}
 if(take(p,BAL_T_FUNCTION)){
  n=node(BAL_N_FUNCTION,tok);
  if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected function name");goto bad;}
  append(n,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;
  char saved_generics[8][32]; size_t saved_generic_count=p->generic_count;
  memcpy(saved_generics,p->generic_types,sizeof(saved_generics)); p->generic_count=0;
  if (take(p, BAL_T_LESS)) {
   do {
    if (p->generic_count >= 8 || !is(p,BAL_T_IDENTIFIER) || cur(p)->length == 0 || cur(p)->length >= sizeof(p->generic_types[0])) { fail(p,"expected generic type parameter (maximum 8)"); goto bad; }
    for (size_t gi=0; gi<p->generic_count; ++gi) if (strlen(p->generic_types[gi])==cur(p)->length && strncmp(p->generic_types[gi],cur(p)->start,cur(p)->length)==0) { fail(p,"duplicate generic type parameter"); goto bad; }
    memcpy(p->generic_types[p->generic_count],cur(p)->start,cur(p)->length); p->generic_types[p->generic_count][cur(p)->length]=0;
    memcpy(n->generic_parameters[p->generic_count], p->generic_types[p->generic_count], cur(p)->length + 1);
    p->generic_count++; n->generic_parameter_count = p->generic_count; p->pos++;
   } while (take(p,BAL_T_COMMA));
   if (!take(p,BAL_T_GREATER)) { fail(p,"expected '>' after generic type parameters"); goto bad; }
  }
  if(!take(p,BAL_T_LEFT_PAREN)){fail(p,"expected '(' after function name");goto bad;}
  BalAstNode*params=node(BAL_N_PARAMETERS,tok);if(!params)goto bad;
  while(!is(p,BAL_T_RIGHT_PAREN)&&!p->failed){if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected parameter name");break;}BalAstNode *param=node(BAL_N_IDENTIFIER,*cur(p));p->pos++;if(take(p,BAL_T_COLON)){if(!parse_type_annotation(p,param->declared_type,sizeof(param->declared_type))){fail(p,"expected valid parameter type after colon");bal_ast_free(param);break;}}append(params,param);if(!take(p,BAL_T_COMMA))break;}
  if(!take(p,BAL_T_RIGHT_PAREN)){fail(p,"expected ')' after parameters");bal_ast_free(params);goto bad;}
  append(n,params);
  char return_type[100]={0};
  if(take(p,BAL_T_COLON)){if(!parse_type_annotation(p,return_type,sizeof(return_type))){fail(p,"expected valid return type after colon");goto bad;}}
  if(p->in_interface||p->allow_abstract){a=node(BAL_N_BLOCK,tok);n->is_abstract=1;}
  else if(take(p,BAL_T_ARROW)){
   BalAstNode *value=parse_expr(p);if(!value)goto bad;
   a=node(BAL_N_BLOCK,tok);BalAstNode *ret=node(BAL_N_RETURN,tok);
   if(!a||!ret){bal_ast_free(value);bal_ast_free(a);bal_ast_free(ret);goto bad;}
   append(ret,value);append(a,ret);
  }else{separators(p);a=parse_block(p);if(!a)goto bad;}
  if(return_type[0])snprintf(a->declared_type,sizeof(a->declared_type),"%s",return_type);
  append(n,a); memcpy(p->generic_types,saved_generics,sizeof(saved_generics)); p->generic_count=saved_generic_count; return n;
 }
 if(is(p,BAL_T_IDENTIFIER)&&(looks_like_generic_call_after_identifier(p)||(p->pos+1<p->t->count&&(p->t->items[p->pos+1].type==BAL_T_LEFT_PAREN||(p->pos+3<p->t->count&&p->t->items[p->pos+1].type==BAL_T_DOT&&p->t->items[p->pos+3].type==BAL_T_LEFT_PAREN))))){
  a=parse_expr(p);if(!a)goto bad;
  n=node(BAL_N_EXPRESSION,tok);if(!n)goto bad;append(n,a);return n;
 }
 if(is(p,BAL_T_IDENTIFIER)){
  BalToken name=*cur(p);p->pos++;
  BalAstNode *target=node(BAL_N_IDENTIFIER,name);
  if(!target)goto bad;
  for(;;){
   if(take(p,BAL_T_DOT)){
    if(!is(p,BAL_T_IDENTIFIER)){fail(p,"expected property name after '.'");bal_ast_free(target);goto bad;}
    BalAstNode *member=node(BAL_N_MEMBER,*cur(p));append(member,target);append(member,node(BAL_N_IDENTIFIER,*cur(p)));p->pos++;target=member;continue;
   }
   if(take(p,BAL_T_LEFT_BRACKET)){
    BalAstNode *idx=node(BAL_N_INDEX,name);BalAstNode *sub=parse_expr(p);
    if(!sub||!take(p,BAL_T_RIGHT_BRACKET)){fail(p,"expected ']' after array index");bal_ast_free(target);bal_ast_free(idx);bal_ast_free(sub);goto bad;}
    append(idx,target);append(idx,sub);target=idx;continue;
   }
   break;
  }
  if(!take(p,BAL_T_ASSIGN)){fail(p,"expected '=' after assignment target");bal_ast_free(target);goto bad;}
  BalNodeKind assignment_kind=target->kind==BAL_N_IDENTIFIER?BAL_N_ASSIGN:(target->kind==BAL_N_MEMBER?BAL_N_MEMBER_ASSIGN:BAL_N_INDEX_ASSIGN);
  n=node(assignment_kind,name);
  if(!n){bal_ast_free(target);goto bad;}
  if(target->kind==BAL_N_IDENTIFIER){bal_ast_free(target);}else append(n,target);
  a=parse_expr(p);if(!a)goto bad;append(n,a);return n;
 }
 fail(p,"expected a statement");
bad:bal_ast_free(n);bal_ast_free(a);return NULL;
}
static BalAstNode *parse_block(Parser*p){if(!take(p,BAL_T_LEFT_BRACE)){fail(p,"expected '{' to begin block");return NULL;}BalAstNode*b=node(BAL_N_BLOCK,*prev(p));if(!b)return NULL;separators(p);while(!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_EOF)&&!p->failed){size_t before=p->pos;BalAstNode*s=parse_statement(p);if(!s){bal_ast_free(b);return NULL;}append(b,s);if(p->pos==before){fail(p,"parser made no progress");bal_ast_free(b);return NULL;}if(!is(p,BAL_T_RIGHT_BRACE)&&!is(p,BAL_T_NEWLINE)&&!is(p,BAL_T_EOF)){fail(p,"expected a newline or '}' after statement");bal_ast_free(b);return NULL;}separators(p);}if(!take(p,BAL_T_RIGHT_BRACE)){fail(p,"expected '}' to close block");bal_ast_free(b);return NULL;}return b;}
int bal_parse(const BalTokenList*t,BalAstNode**root,BalParseError*e){if(root)*root=NULL;if(!t||!root||!t->items||!t->count)return 0;if(e)memset(e,0,sizeof(*e));Parser p={.t=t,.pos=0,.e=e,.failed=0,.in_interface=0,.allow_abstract=0,.generic_types={{0}},.generic_count=0};BalToken start=*cur(&p);BalAstNode*r=node(BAL_N_PROGRAM,start);if(!r)return 0;separators(&p);while(!is(&p,BAL_T_EOF)&&!p.failed){size_t before=p.pos;BalAstNode*s=parse_statement(&p);if(!s){p.failed=1;break;}append(r,s);if(!is(&p,BAL_T_NEWLINE)&&!is(&p,BAL_T_EOF)&&!is(&p,BAL_T_RIGHT_BRACE)){fail(&p,"expected a newline after statement");break;}separators(&p);if(before==p.pos){fail(&p,"parser made no progress");break;}}if(p.failed){bal_ast_free(r);return 0;}*root=r;return 1;}
