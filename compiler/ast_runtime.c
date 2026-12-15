#include "ast_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

/*
 * BAL values are copied by value and may share arrays, maps, and objects.
 * Track runtime allocations centrally and release them at session shutdown.
 */
typedef union RuntimeAllocation RuntimeAllocation;
union RuntimeAllocation {
    struct { RuntimeAllocation *next; size_t size; } info;
    max_align_t alignment;
};
static RuntimeAllocation *runtime_allocations;

static void *runtime_malloc(size_t size) {
    if (size > SIZE_MAX - sizeof(RuntimeAllocation)) return NULL;
    if (size == 0) size = 1;
    RuntimeAllocation *block = malloc(sizeof(*block) + size);
    if (!block) return NULL;
    block->info.size = size;
    block->info.next = runtime_allocations;
    runtime_allocations = block;
    return (void *)(block + 1);
}
static void *runtime_calloc(size_t count, size_t size) {
    if (size && count > SIZE_MAX / size) return NULL;
    size_t total = count * size;
    void *memory = runtime_malloc(total);
    if (memory) memset(memory, 0, total);
    return memory;
}
static void runtime_free(void *memory) {
    if (!memory) return;
    RuntimeAllocation **link = &runtime_allocations;
    while (*link) {
        RuntimeAllocation *block = *link;
        if ((void *)(block + 1) == memory) {
            *link = block->info.next;
            free(block);
            return;
        }
        link = &block->info.next;
    }
}
static void *runtime_realloc(void *memory, size_t size) {
    if (!memory) return runtime_malloc(size);
    if (!size) { runtime_free(memory); return NULL; }
    RuntimeAllocation *block = runtime_allocations;
    while (block && (void *)(block + 1) != memory) block = block->info.next;
    if (!block || size > SIZE_MAX - sizeof(RuntimeAllocation)) return NULL;
    void *replacement = runtime_malloc(size);
    if (!replacement) return NULL;
    memcpy(replacement, memory, block->info.size < size ? block->info.size : size);
    runtime_free(memory);
    return replacement;
}
static void runtime_release_all(void) {
    while (runtime_allocations) {
        RuntimeAllocation *next = runtime_allocations->info.next;
        free(runtime_allocations);
        runtime_allocations = next;
    }
}
#define malloc runtime_malloc
#define calloc runtime_calloc
#define realloc runtime_realloc
#define free runtime_free


#define AST_MAX_VARS 256
#define AST_MAX_FUNCTIONS 128
#define AST_MAX_CALL_DEPTH 64

typedef struct AstValue AstValue;
typedef struct { AstValue *items; int count; } AstArray;
typedef struct AstMap AstMap;
typedef struct AstObject AstObject;
typedef struct AstProperty AstProperty;
struct AstObject { char class_name[100]; unsigned long id; AstProperty *properties; int property_count; };
struct AstValue { char name[100]; char text[512]; int is_string; int is_array; int is_map; int is_object; int is_super; double number; AstArray *array; AstMap *map; AstObject *object; };
struct AstProperty { char name[100]; AstValue value; int is_private; int owner_class; };
typedef struct { char key[100]; AstValue value; } AstMapEntry;
struct AstMap { AstMapEntry *items; int count; };
typedef struct { char name[100]; AstValue value; } AstVariable;
typedef struct { char name[100]; BalAstNode *params; BalAstNode *body; } AstFunction;
typedef struct { char name[100]; BalAstNode *body; } AstInterface;
typedef struct { char name[100]; char parent[100]; BalAstNode *body; AstProperty static_properties[128]; int static_property_count; char interfaces[16][100]; int interface_count; int is_abstract; } AstClass;

static AstVariable ast_vars[AST_MAX_VARS];
static int ast_var_count;
static AstFunction ast_functions[AST_MAX_FUNCTIONS];
static int ast_function_count;
#define AST_MAX_CLASSES 128
#define AST_MAX_OBJECTS 1024
static AstClass ast_classes[AST_MAX_CLASSES];
static AstInterface ast_interfaces[AST_MAX_CLASSES];
static int ast_interface_count;
static int ast_class_count;
static unsigned long ast_object_count;
static int ast_returning;
static AstValue ast_return_value;
static int ast_call_depth;
static int ast_super_class_index = -1;
static int ast_current_class_index = -1;
static int ast_runtime_error;
static char ast_error_message[512];
static void bal_runtime_error(const char *format, ...) {
    va_list args; va_start(args, format);
    vsnprintf(ast_error_message, sizeof(ast_error_message), format, args);
    va_end(args);
    fprintf(stderr, "BAL Runtime Error: %s", ast_error_message);
    if (!strchr(ast_error_message, '\n')) fputc('\n', stderr);
    ast_runtime_error = 1;
}
static int ast_breaking, ast_continuing, ast_loop_depth;
#define AST_MAX_MODULES 64
static char *ast_module_paths[AST_MAX_MODULES];
static char *ast_module_sources[AST_MAX_MODULES];
static BalAstNode *ast_module_roots[AST_MAX_MODULES];
static int ast_module_count;
static int ast_import_depth;
static int bal_register_ast_functions(BalAstNode *root);
static int bal_register_ast_classes(BalAstNode *root);
static int load_module(const char *path);

static BalAstNode *child_at(BalAstNode *n, int index) {
    BalAstNode *c = n ? n->child : NULL;
    while (c && index-- > 0) c = c->next;
    return c;
}
static void token_text(BalToken t, char *out, size_t size) {
    size_t n = t.length < size - 1 ? t.length : size - 1;
    memcpy(out, t.start, n); out[n] = '\0';
}
static AstValue number_value(double n) {
    AstValue v; memset(&v, 0, sizeof(v)); v.number=n;
    snprintf(v.text,sizeof(v.text),"%g",n); return v;
}
static AstValue string_value(const char *s) {
    AstValue v; memset(&v,0,sizeof(v)); v.is_string=1;
    snprintf(v.text,sizeof(v.text),"%s",s ? s : ""); return v;
}
static int object_property_index(AstObject *object, const char *name) {
    if (!object) return -1;
    for (int i=0;i<object->property_count;i++) if (strcmp(object->properties[i].name,name)==0) return i;
    return -1;
}
static int object_property_set(AstObject *object, const char *name, AstValue value) {
    int i=object_property_index(object,name);
    if(i<0) {
        if(object->property_count>=128){bal_runtime_error("object property limit exceeded.\n");ast_runtime_error=1;return 0;}
        AstProperty *items=realloc(object->properties,(size_t)(object->property_count+1)*sizeof(AstProperty));
        if(!items){bal_runtime_error("out of memory adding object property.\n");ast_runtime_error=1;return 0;}
        object->properties=items;i=object->property_count++;
        snprintf(object->properties[i].name,sizeof(object->properties[i].name),"%s",name);
    }
    object->properties[i].value=value;return 1;
}
static int interface_index(const char *name) { for(int i=0;i<ast_interface_count;i++)if(strcmp(ast_interfaces[i].name,name)==0)return i;return -1;}
static int class_index(const char *name) {
    for (int i = 0; i < ast_class_count; i++) if (strcmp(ast_classes[i].name, name) == 0) return i;
    return -1;
}
static int variable_index(const char *name) {
    for(int i=0;i<ast_var_count;i++) if(strcmp(ast_vars[i].name,name)==0) return i;
    return -1;
}
static void variable_set(const char *name, AstValue value) {
    int i=variable_index(name);
    if(i<0) {
        if(ast_var_count>=AST_MAX_VARS) { bal_runtime_error("variable limit exceeded.\n"); ast_runtime_error=1; return; }
        i=ast_var_count++; snprintf(ast_vars[i].name,sizeof(ast_vars[i].name),"%s",name);
    }
    ast_vars[i].value=value;
}
static AstValue eval(BalAstNode *n);
static void execute(BalAstNode *n);

static int builtin_number_args(BalAstNode *args, int expected, const char *name, AstValue *values) {
    int count=0;
    for(BalAstNode *a=args?args->child:NULL;a;a=a->next) {
        if(count>=expected) {
            bal_runtime_error("%s() expects %d argument%s.\\n",name,expected,expected==1?"":"s");
            ast_runtime_error=1;
            return 0;
        }
        values[count]=eval(a);
        if(ast_runtime_error)return 0;
        if(values[count].is_string||values[count].is_array) {
            bal_runtime_error("%s() requires numeric arguments.\\n",name);
            ast_runtime_error=1;
            return 0;
        }
        count++;
    }
    if(count!=expected) {
        bal_runtime_error("%s() expects %d argument%s, got %d.\\n",name,expected,expected==1?"":"s",count);
        ast_runtime_error=1;
        return 0;
    }
    return 1;
}
static double bal_sqrt(double x) {
    if(x==0)return 0;
    double guess=x>1?x:1;
    for(int i=0;i<100;i++) {
        double next=0.5*(guess+x/guess);
        if(next==guess)return next;
        guess=next;
    }
    return guess;
}
static double bal_floor(double x) {
    long long whole=(long long)x;
    return (double)(x<(double)whole?whole-1:whole);
}
static double bal_ceil(double x) {
    long long whole=(long long)x;
    return (double)(x>(double)whole?whole+1:whole);
}

static int builtin_collect_args(BalAstNode *args, AstValue *values, int expected, const char *name) {
    int count=0;
    for(BalAstNode *a=args?args->child:NULL;a;a=a->next) {
        if(count>=expected) {
            bal_runtime_error("%s() expects %d argument%s.\n",name,expected,expected==1?"":"s");
            ast_runtime_error=1; return 0;
        }
        values[count]=eval(a);
        if(ast_runtime_error)return 0;
        count++;
    }
    if(count!=expected) {
        bal_runtime_error("%s() expects %d argument%s, got %d.\n",name,expected,expected==1?"":"s",count);
        ast_runtime_error=1; return 0;
    }
    return 1;
}
static int require_string(AstValue value, const char *name) {
    if(!value.is_string) {
        bal_runtime_error("%s() requires string arguments.\n",name);
        ast_runtime_error=1; return 0;
    }
    return 1;
}
static AstValue string_split(const char *text, const char *separator) {
    AstValue result; memset(&result,0,sizeof(result));
    result.is_array=1; result.array=calloc(1,sizeof(AstArray));
    if(!result.array) { bal_runtime_error("out of memory in split().\n"); ast_runtime_error=1; return number_value(0); }
    size_t sep_len=strlen(separator);
    if(sep_len==0) { bal_runtime_error("split() separator cannot be empty.\n"); ast_runtime_error=1; return number_value(0); }
    const char *part=text, *match;
    while((match=strstr(part,separator))!=NULL) {
        size_t len=(size_t)(match-part); char piece[512];
        if(len>=sizeof(piece))len=sizeof(piece)-1;
        memcpy(piece,part,len); piece[len]='\0';
        AstValue *items=realloc(result.array->items,(size_t)(result.array->count+1)*sizeof(AstValue));
        if(!items){bal_runtime_error("out of memory in split().\n");ast_runtime_error=1;return number_value(0);}
        result.array->items=items; result.array->items[result.array->count++]=string_value(piece);
        part=match+sep_len;
    }
    AstValue *items=realloc(result.array->items,(size_t)(result.array->count+1)*sizeof(AstValue));
    if(!items){bal_runtime_error("out of memory in split().\n");ast_runtime_error=1;return number_value(0);}
    result.array->items=items; result.array->items[result.array->count++]=string_value(part);
    snprintf(result.text,sizeof(result.text),"<array:%d>",result.array->count);
    return result;
}

static AstValue invoke_ast_callable(BalAstNode *params,BalAstNode *body,BalAstNode *args,const char *name,AstObject *receiver,int declaring_class,int require_return){
 AstValue values[32];int argc=0;for(BalAstNode*a=args?args->child:NULL;a;a=a->next){if(argc>=32){bal_runtime_error("too many arguments for '%s'.\\n",name);ast_runtime_error=1;return number_value(0);}values[argc++]=eval(a);if(ast_runtime_error)return number_value(0);}
 int expected=0;for(BalAstNode*p=params?params->child:NULL;p;p=p->next)expected++;
 if(argc!=expected){bal_runtime_error("'%s' expects %d arguments, got %d.\\n",name,expected,argc);ast_runtime_error=1;return number_value(0);}
 if(ast_call_depth>=AST_MAX_CALL_DEPTH){bal_runtime_error("maximum function call depth exceeded.\\n");ast_runtime_error=1;return number_value(0);}
 AstVariable saved[AST_MAX_VARS];int saved_count=ast_var_count;memcpy(saved,ast_vars,sizeof(ast_vars));
 int was_returning=ast_returning;AstValue previous_return=ast_return_value;int saved_loop_depth=ast_loop_depth;int saved_super_class=ast_super_class_index;int saved_current_class=ast_current_class_index;
 ast_loop_depth=0;ast_breaking=ast_continuing=0;ast_current_class_index=declaring_class;ast_super_class_index=(declaring_class>=0&&ast_classes[declaring_class].parent[0])?class_index(ast_classes[declaring_class].parent):-1;ast_returning=0;ast_return_value=number_value(0);ast_call_depth++;
 if(receiver){AstValue self;memset(&self,0,sizeof(self));self.is_object=1;self.object=receiver;snprintf(self.text,sizeof(self.text),"<%s object #%lu>",receiver->class_name,receiver->id);variable_set("this",self);}else if(declaring_class>=0)variable_set("this",number_value(0));
 int index=0;for(BalAstNode*p=params?params->child:NULL;p;p=p->next){char param[100];token_text(p->token,param,sizeof(param));variable_set(param,values[index++]);}
 execute(body);AstValue result=ast_return_value;int returned=ast_returning;ast_call_depth--;
 memcpy(ast_vars,saved,sizeof(ast_vars));ast_var_count=saved_count;ast_returning=was_returning;ast_return_value=previous_return;ast_loop_depth=saved_loop_depth;ast_super_class_index=saved_super_class;ast_current_class_index=saved_current_class;ast_breaking=ast_continuing=0;
 if(ast_runtime_error)return number_value(0);if(require_return&&!returned){bal_runtime_error("function '%s' finished without returning a value.\\n",name);ast_runtime_error=1;return number_value(0);}return returned?result:number_value(0);
}
static BalAstNode *class_method_from(int class_id,const char *name,int *owner){
 while(class_id>=0){AstClass *klass=&ast_classes[class_id];
  for(BalAstNode*m=klass->body?klass->body->child:NULL;m;m=m->next)if(m->kind==BAL_N_FUNCTION&&!m->is_static&&!m->is_abstract){char b[100];token_text(child_at(m,0)->token,b,sizeof(b));if(strcmp(b,name)==0){if(owner)*owner=class_id;return m;}}
  class_id=klass->parent[0]?class_index(klass->parent):-1;
 }
 return NULL;
}
static int static_property_index(AstClass *klass,const char *name){if(!klass)return -1;for(int i=0;i<klass->static_property_count;i++)if(strcmp(klass->static_properties[i].name,name)==0)return i;return -1;}
static int static_property_owner(int class_id,const char *name,int *owner){while(class_id>=0){int pi=static_property_index(&ast_classes[class_id],name);if(pi>=0){if(owner)*owner=class_id;return pi;}class_id=ast_classes[class_id].parent[0]?class_index(ast_classes[class_id].parent):-1;}return -1;}
static BalAstNode *class_static_method_from(int class_id,const char *name,int *owner){while(class_id>=0){AstClass *klass=&ast_classes[class_id];for(BalAstNode*m=klass->body?klass->body->child:NULL;m;m=m->next)if(m->kind==BAL_N_FUNCTION&&m->is_static){char b[100];token_text(child_at(m,0)->token,b,sizeof(b));if(strcmp(b,name)==0){if(owner)*owner=class_id;return m;}}class_id=klass->parent[0]?class_index(klass->parent):-1;}return NULL;}
static int class_initialize_fields(AstClass *klass,AstObject *object){int owner=class_index(klass->name);if(klass->parent[0]){int parent=class_index(klass->parent);if(parent<0){bal_runtime_error("unknown parent class '%s'.\\n",klass->parent);ast_runtime_error=1;return 0;}if(!class_initialize_fields(&ast_classes[parent],object))return 0;}for(BalAstNode *member=klass->body?klass->body->child:NULL;member;member=member->next)if(member->kind==BAL_N_LET&&!member->is_static){char property_name[100];token_text(child_at(member,0)->token,property_name,sizeof(property_name));AstValue initial=eval(child_at(member,1));if(ast_runtime_error||!object_property_set(object,property_name,initial))return 0;int pi=object_property_index(object,property_name);if(pi>=0){object->properties[pi].is_private=member->visibility==1;object->properties[pi].owner_class=owner;}}return 1;}
static AstValue eval_call(BalAstNode *n) {
    BalAstNode *name_node=child_at(n,0), *args=child_at(n,1);
    char name[100]; token_text(name_node->token,name,sizeof(name));
    int class_id = class_index(name);
    if (class_id >= 0) {
        if(ast_classes[class_id].is_abstract){bal_runtime_error("cannot instantiate abstract class '%s'.\\n",name);ast_runtime_error=1;return number_value(0);}
        if (ast_object_count >= AST_MAX_OBJECTS) {
            bal_runtime_error("object limit exceeded.\n");
            ast_runtime_error = 1;
            return number_value(0);
        }
        AstObject *object = calloc(1, sizeof(AstObject));
        if (!object) {
            bal_runtime_error("out of memory creating object.\n");
            ast_runtime_error = 1;
            return number_value(0);
        }
        snprintf(object->class_name, sizeof(object->class_name), "%s", ast_classes[class_id].name);
        object->id = ++ast_object_count;
        if(!class_initialize_fields(&ast_classes[class_id],object)){free(object->properties);free(object);return number_value(0);}
        int initializer_owner=-1;BalAstNode *initializer=class_method_from(class_id,"init",&initializer_owner);
        if(initializer){(void)invoke_ast_callable(child_at(initializer,1),child_at(initializer,2),args,"constructor",object,initializer_owner,0);if(ast_runtime_error){free(object->properties);free(object);return number_value(0);}}
        else if(args&&args->child){bal_runtime_error("class '%s' has no init() constructor but arguments were provided.\\n",name);ast_runtime_error=1;free(object->properties);free(object);return number_value(0);}
        AstValue result; memset(&result, 0, sizeof(result));
        result.is_object = 1; result.object = object;
        snprintf(result.text, sizeof(result.text), "<%s object #%lu>", object->class_name, object->id);
        return result;
    }
    if (strcmp(name, "is_object") == 0) {
        AstValue values[1];
        if (!builtin_collect_args(args, values, 1, name)) return number_value(0);
        return number_value(values[0].is_object && values[0].object != NULL);
    }
    if(strcmp(name,"map")==0) {
        if(args&&args->child){bal_runtime_error("map() expects no arguments.\n");ast_runtime_error=1;return number_value(0);}
        AstValue result; memset(&result,0,sizeof(result)); result.is_map=1; result.map=calloc(1,sizeof(AstMap));
        if(!result.map){bal_runtime_error("out of memory creating map.\n");ast_runtime_error=1;return number_value(0);}
        snprintf(result.text,sizeof(result.text),"<map:0>"); return result;
    }
    if(strcmp(name,"set")==0) {
        AstValue v[3]; if(!builtin_collect_args(args,v,3,name))return number_value(0);
        if(!v[0].is_map||!v[0].map||!v[1].is_string){bal_runtime_error("set() expects a map, string key, and value.\n");ast_runtime_error=1;return number_value(0);}
        const char *key=v[1].text;
        for(int i=0;i<v[0].map->count;i++) if(strcmp(v[0].map->items[i].key,key)==0){v[0].map->items[i].value=v[2];return number_value(1);}
        if(v[0].map->count>=256){bal_runtime_error("map entry limit exceeded.\n");ast_runtime_error=1;return number_value(0);}
        AstMapEntry *items=realloc(v[0].map->items,(size_t)(v[0].map->count+1)*sizeof(AstMapEntry));
        if(!items){bal_runtime_error("out of memory growing map.\n");ast_runtime_error=1;return number_value(0);}
        v[0].map->items=items; AstMapEntry *entry=&items[v[0].map->count++];
        snprintf(entry->key,sizeof(entry->key),"%s",key); entry->value=v[2];
        snprintf(v[0].text,sizeof(v[0].text),"<map:%d>",v[0].map->count); return number_value(1);
    }
    if(strcmp(name,"get")==0||strcmp(name,"has_key")==0) {
        AstValue v[2]; if(!builtin_collect_args(args,v,2,name))return number_value(0);
        if(!v[0].is_map||!v[0].map||!v[1].is_string){bal_runtime_error("%s() expects a map and string key.\n",name);ast_runtime_error=1;return number_value(0);}
        for(int i=0;i<v[0].map->count;i++) if(strcmp(v[0].map->items[i].key,v[1].text)==0)return strcmp(name,"get")==0?v[0].map->items[i].value:number_value(1);
        if(strcmp(name,"has_key")==0)return number_value(0);
        bal_runtime_error("get() key '%s' does not exist.\n",v[1].text);ast_runtime_error=1;return number_value(0);
    }
    if(strcmp(name,"keys")==0) {
        AstValue v[1]; if(!builtin_collect_args(args,v,1,name))return number_value(0);
        if(!v[0].is_map||!v[0].map){bal_runtime_error("keys() expects a map.\n");ast_runtime_error=1;return number_value(0);}
        AstValue result; memset(&result,0,sizeof(result)); result.is_array=1; result.array=calloc(1,sizeof(AstArray));
        if(!result.array){bal_runtime_error("out of memory creating keys array.\n");ast_runtime_error=1;return number_value(0);}
        for(int i=0;i<v[0].map->count;i++){AstValue *items=realloc(result.array->items,(size_t)(result.array->count+1)*sizeof(AstValue));if(!items){bal_runtime_error("out of memory growing keys array.\n");ast_runtime_error=1;return number_value(0);}result.array->items=items;result.array->items[result.array->count++]=string_value(v[0].map->items[i].key);}
        snprintf(result.text,sizeof(result.text),"<array:%d>",result.array->count);return result;
    }
    if(strcmp(name,"upper")==0||strcmp(name,"lower")==0||strcmp(name,"trim")==0) {
        AstValue v[1]; if(!builtin_collect_args(args,v,1,name)||!require_string(v[0],name))return string_value("");
        char buffer[512]; snprintf(buffer,sizeof(buffer),"%s",v[0].text);
        if(strcmp(name,"trim")==0) {
            char *start=buffer; while(isspace((unsigned char)*start))start++;
            char *end=start+strlen(start); while(end>start&&isspace((unsigned char)end[-1]))end--;
            *end='\0'; memmove(buffer,start,(size_t)(end-start)+1);
        } else {
            for(size_t i=0;buffer[i];i++) {
                unsigned char c=(unsigned char)buffer[i];
                buffer[i]=(char)(strcmp(name,"upper")==0?toupper(c):tolower(c));
            }
        }
        return string_value(buffer);
    }
    if(strcmp(name,"contains")==0) {
        AstValue v[2]; if(!builtin_collect_args(args,v,2,name)||!require_string(v[0],name)||!require_string(v[1],name))return number_value(0);
        return number_value(strstr(v[0].text,v[1].text)!=NULL);
    }
    if(strcmp(name,"replace")==0) {
        AstValue v[3]; if(!builtin_collect_args(args,v,3,name)||!require_string(v[0],name)||!require_string(v[1],name)||!require_string(v[2],name))return string_value("");
        if(!v[1].text[0]) { bal_runtime_error("replace() search text cannot be empty.\n"); ast_runtime_error=1; return string_value(""); }
        char buffer[512]; size_t used=0; const char *p=v[0].text,*found; size_t old_len=strlen(v[1].text),new_len=strlen(v[2].text);
        while((found=strstr(p,v[1].text))!=NULL) {
            size_t chunk=(size_t)(found-p); if(chunk>sizeof(buffer)-1-used)chunk=sizeof(buffer)-1-used;
            memcpy(buffer+used,p,chunk); used+=chunk;
            size_t add=new_len; if(add>sizeof(buffer)-1-used)add=sizeof(buffer)-1-used;
            memcpy(buffer+used,v[2].text,add); used+=add; p=found+old_len;
            if(used==sizeof(buffer)-1)break;
        }
        size_t tail=strlen(p); if(tail>sizeof(buffer)-1-used)tail=sizeof(buffer)-1-used;
        memcpy(buffer+used,p,tail); used+=tail; buffer[used]='\0';
        return string_value(buffer);
    }
    if(strcmp(name,"split")==0) {
        AstValue v[2]; if(!builtin_collect_args(args,v,2,name)||!require_string(v[0],name)||!require_string(v[1],name))return number_value(0);
        return string_split(v[0].text,v[1].text);
    }
    if(strcmp(name,"join")==0) {
        AstValue v[2]; if(!builtin_collect_args(args,v,2,name)||!require_string(v[1],name))return string_value("");
        if(!v[0].is_array||!v[0].array) { bal_runtime_error("join() first argument must be an array.\n"); ast_runtime_error=1; return string_value(""); }
        char buffer[512]; size_t used=0;
        for(int i=0;i<v[0].array->count;i++) {
            AstValue item=v[0].array->items[i];
            if(item.is_array) { bal_runtime_error("join() does not support nested arrays.\n"); ast_runtime_error=1; return string_value(""); }
            if(i>0) { size_t sep=strlen(v[1].text); if(sep>sizeof(buffer)-1-used)sep=sizeof(buffer)-1-used; memcpy(buffer+used,v[1].text,sep); used+=sep; }
            size_t len=strlen(item.text); if(len>sizeof(buffer)-1-used)len=sizeof(buffer)-1-used; memcpy(buffer+used,item.text,len); used+=len;
        }
        buffer[used]='\0'; return string_value(buffer);
    }
    if(strcmp(name,"read_file")==0) {
        AstValue v[1];
        if(!builtin_collect_args(args,v,1,name)||!require_string(v[0],name))return string_value("");
        FILE *file=fopen(v[0].text,"rb");
        if(!file){bal_runtime_error("read_file() could not open '%s'.\n",v[0].text);ast_runtime_error=1;return string_value("");}
        char buffer[512]; size_t used=0; int ch;
        while((ch=fgetc(file))!=EOF) {
            if(used>=sizeof(buffer)-1) {
                bal_runtime_error("read_file() supports files up to 511 bytes.\n");
                ast_runtime_error=1; fclose(file); return string_value("");
            }
            buffer[used++]=(char)ch;
        }
        if(ferror(file)){bal_runtime_error("read_file() failed while reading '%s'.\n",v[0].text);ast_runtime_error=1;fclose(file);return string_value("");}
        if(fclose(file)!=0){bal_runtime_error("read_file() could not close '%s'.\n",v[0].text);ast_runtime_error=1;return string_value("");}
        buffer[used]='\0'; return string_value(buffer);
    }
    if(strcmp(name,"write_file")==0||strcmp(name,"append_file")==0) {
        AstValue v[2];
        if(!builtin_collect_args(args,v,2,name)||!require_string(v[0],name)||!require_string(v[1],name))return number_value(0);
        const char *mode=strcmp(name,"write_file")==0?"wb":"ab";
        FILE *file=fopen(v[0].text,mode);
        if(!file){bal_runtime_error("%s() could not open '%s'.\n",name,v[0].text);ast_runtime_error=1;return number_value(0);}
        size_t length=strlen(v[1].text);
        size_t written=fwrite(v[1].text,1,length,file);
        int close_result=fclose(file);
        if(written!=length||close_result!=0){bal_runtime_error("%s() failed writing '%s'.\n",name,v[0].text);ast_runtime_error=1;return number_value(0);}
        return number_value((double)written);
    }
    if(strcmp(name,"input")==0) {
        if(args&&args->child&&args->child->next) {
            bal_runtime_error("input() accepts zero or one prompt argument.\n");
            ast_runtime_error=1;
            return string_value("");
        }
        if(args&&args->child) {
            AstValue prompt=eval(args->child);
            if(ast_runtime_error)return string_value("");
            if(prompt.is_array) {
                bal_runtime_error("input() prompt must be text or a number.\n");
                ast_runtime_error=1;
                return string_value("");
            }
            printf("%s",prompt.text);
            fflush(stdout);
        }
        char buffer[512];
        if(!fgets(buffer,sizeof(buffer),stdin)) {
            bal_runtime_error("input() could not read from standard input.\n");
            ast_runtime_error=1;
            return string_value("");
        }
        buffer[strcspn(buffer,"\r\n")]='\0';
        return string_value(buffer);
    }
    if(strcmp(name,"to_number")==0) {
        if(!args||!args->child||args->child->next) {
            bal_runtime_error("to_number() expects exactly one argument.\n");
            ast_runtime_error=1;
            return number_value(0);
        }
        AstValue value=eval(args->child);
        if(ast_runtime_error)return number_value(0);
        if(!value.is_string) {
            if(value.is_array) {
                bal_runtime_error("to_number() requires a number or numeric string.\n");
                ast_runtime_error=1;
                return number_value(0);
            }
            return value;
        }
        char *start=value.text;
        while(isspace((unsigned char)*start))start++;
        if(*start=='\0') {
            bal_runtime_error("to_number() received an empty string.\n");
            ast_runtime_error=1;
            return number_value(0);
        }
        errno=0;
        char *end=NULL;
        double number=strtod(start,&end);
        while(end&&isspace((unsigned char)*end))end++;
        if(end==start||!end||*end!='\0'||errno==ERANGE||number!=number||number>1.7976931348623157e308||number< -1.7976931348623157e308) {
            bal_runtime_error("to_number() received invalid numeric text.\n");
            ast_runtime_error=1;
            return number_value(0);
        }
        return number_value(number);
    }
    if(strcmp(name,"to_string")==0) {
        if(!args||!args->child||args->child->next) {
            bal_runtime_error("to_string() expects exactly one argument.\n");
            ast_runtime_error=1;
            return string_value("");
        }
        AstValue value=eval(args->child);
        if(ast_runtime_error)return string_value("");
        if(value.is_array) {
            bal_runtime_error("to_string() does not yet support arrays.\n");
            ast_runtime_error=1;
            return string_value("");
        }
        if(value.is_string)return value;
        char buffer[512];
        snprintf(buffer,sizeof(buffer),"%g",value.number);
        return string_value(buffer);
    }
    if(strcmp(name,"abs")==0) {
        AstValue v[1]; if(!builtin_number_args(args,1,name,v))return number_value(0);
        return number_value(v[0].number<0?-v[0].number:v[0].number);
    }
    if(strcmp(name,"sqrt")==0) {
        AstValue v[1]; if(!builtin_number_args(args,1,name,v))return number_value(0);
        if(v[0].number<0) { bal_runtime_error("sqrt() requires a non-negative number.\n");ast_runtime_error=1;return number_value(0); }
        return number_value(bal_sqrt(v[0].number));
    }
    if(strcmp(name,"pow")==0) {
        AstValue v[2]; if(!builtin_number_args(args,2,name,v))return number_value(0);
        double exponent=v[1].number;
        if(exponent>10000||exponent< -10000||(double)(long long)exponent!=exponent) {
            bal_runtime_error("pow() currently requires a whole-number exponent between -10000 and 10000.\n");ast_runtime_error=1;return number_value(0);
        }
        long long power=(long long)exponent; int negative=power<0;
        unsigned long long count=(unsigned long long)(negative?-power:power);
        double base=v[0].number,result=1;
        while(count) { if(count&1)result*=base; count>>=1; if(count)base*=base; }
        if(negative) { if(result==0){bal_runtime_error("pow() cannot raise zero to a negative exponent.\n");ast_runtime_error=1;return number_value(0);} result=1/result; }
        return number_value(result);
    }
    if(strcmp(name,"round")==0||strcmp(name,"floor")==0||strcmp(name,"ceil")==0) {
        AstValue v[1]; if(!builtin_number_args(args,1,name,v))return number_value(0);
        double x=v[0].number;
        if(x>9.22e18||x< -9.22e18){bal_runtime_error("%s() input is outside the supported integer range.\n",name);ast_runtime_error=1;return number_value(0);}
        if(strcmp(name,"floor")==0)return number_value(bal_floor(x));
        if(strcmp(name,"ceil")==0)return number_value(bal_ceil(x));
        return number_value(x<0?(double)(long long)(x-0.5):(double)(long long)(x+0.5));
    }
    if(strcmp(name,"min")==0||strcmp(name,"max")==0) {
        AstValue v[2]; if(!builtin_number_args(args,2,name,v))return number_value(0);
        return number_value(strcmp(name,"min")==0?(v[0].number<v[1].number?v[0].number:v[1].number):(v[0].number>v[1].number?v[0].number:v[1].number));
    }
    if(strcmp(name,"length")==0){
        if(!args||!args->child||args->child->next){bal_runtime_error("length() expects exactly one argument.\n");ast_runtime_error=1;return number_value(0);}
        AstValue v=eval(args->child);
        if(v.is_array&&v.array)return number_value(v.array->count);
        if(v.is_map&&v.map)return number_value(v.map->count);
        if(v.is_string)return number_value((double)strlen(v.text));
        bal_runtime_error("length() requires an array or string.\n");ast_runtime_error=1;return number_value(0);
    }
    if(strcmp(name,"push")==0){
        if(!args||!args->child||!args->child->next||args->child->next->next){bal_runtime_error("push() expects an array and one value.\n");ast_runtime_error=1;return number_value(0);}
        AstValue arr=eval(args->child), item=eval(args->child->next);
        if(ast_runtime_error)return number_value(0);
        if(!arr.is_array||!arr.array){bal_runtime_error("push() requires an array as its first argument.\n");ast_runtime_error=1;return number_value(0);}
        AstValue *items=realloc(arr.array->items,(size_t)(arr.array->count+1)*sizeof(AstValue));
        if(!items){bal_runtime_error("out of memory growing array.\n");ast_runtime_error=1;return number_value(0);}
        arr.array->items=items;arr.array->items[arr.array->count++]=item;
        snprintf(arr.text,sizeof(arr.text),"<array:%d>",arr.array->count);
        return number_value(arr.array->count);
    }
    if(strcmp(name,"pop")==0){
        if(!args||!args->child||args->child->next){bal_runtime_error("pop() expects exactly one array.\n");ast_runtime_error=1;return number_value(0);}
        AstValue arr=eval(args->child);
        if(ast_runtime_error)return number_value(0);
        if(!arr.is_array||!arr.array||arr.array->count==0){bal_runtime_error("pop() requires a non-empty array.\n");ast_runtime_error=1;return number_value(0);}
        return arr.array->items[--arr.array->count];
    }
    int fi=-1;
    for(int i=0;i<ast_function_count;i++) if(strcmp(ast_functions[i].name,name)==0){fi=i;break;}
    if(fi<0){bal_runtime_error("unknown function '%s'.\n",name);ast_runtime_error=1;return number_value(0);}
    return invoke_ast_callable(ast_functions[fi].params,ast_functions[fi].body,args,name,NULL,-1,1);
}
static AstValue eval(BalAstNode *n) {
    if(!n || ast_runtime_error) return number_value(0);
    if(n->kind==BAL_N_NUMBER){char b[128];token_text(n->token,b,sizeof(b));return number_value(strtod(b,NULL));}
    if(n->kind==BAL_N_STRING){char b[512];token_text(n->token,b,sizeof(b));size_t l=strlen(b);if(l>=2){b[l-1]='\0';return string_value(b+1);}return string_value(b);}
    if(n->kind==BAL_N_ARRAY){
        AstValue v; memset(&v,0,sizeof(v)); v.is_array=1; v.array=calloc(1,sizeof(AstArray));
        if(!v.array){bal_runtime_error("out of memory creating array.\n");ast_runtime_error=1;return number_value(0);}
        for(BalAstNode *e=n->child;e;e=e->next){
            AstValue item=eval(e); if(ast_runtime_error)return number_value(0);
            AstValue *items=realloc(v.array->items,(size_t)(v.array->count+1)*sizeof(AstValue));
            if(!items){bal_runtime_error("out of memory growing array.\n");ast_runtime_error=1;return number_value(0);}
            v.array->items=items; v.array->items[v.array->count++]=item;
        }
        snprintf(v.text,sizeof(v.text),"<array:%d>",v.array->count); return v;
    }
    if(n->kind==BAL_N_METHOD_CALL){
        BalAstNode *receiver_node=child_at(n,0);char method_name[100];token_text(child_at(n,1)->token,method_name,sizeof(method_name));
        if(receiver_node&&receiver_node->kind==BAL_N_IDENTIFIER){char class_name[100];token_text(receiver_node->token,class_name,sizeof(class_name));int ci=class_index(class_name);if(ci>=0){int owner=-1;BalAstNode *method=class_static_method_from(ci,method_name,&owner);if(!method){bal_runtime_error("class '%s' has no static method '%s'.\\n",class_name,method_name);ast_runtime_error=1;return number_value(0);}if(method->visibility==1&&ast_current_class_index!=owner){bal_runtime_error("private static method access denied.\\n");ast_runtime_error=1;return number_value(0);}return invoke_ast_callable(child_at(method,1),child_at(method,2),child_at(n,2),method_name,NULL,owner,0);}}
        AstValue receiver=eval(receiver_node);
        if(ast_runtime_error)return number_value(0);
        if(!receiver.is_object||!receiver.object){bal_runtime_error("method call requires an object receiver or class static method.\\n");ast_runtime_error=1;return number_value(0);}
        int ci=receiver.is_super?ast_super_class_index:class_index(receiver.object->class_name);int method_owner=-1;BalAstNode *method=class_method_from(ci,method_name,&method_owner);
        if(!method||method->is_static){bal_runtime_error("class '%s' has no instance method '%s'.\\n",receiver.object->class_name,method_name);ast_runtime_error=1;return number_value(0);}
        if(method->visibility==1&&ast_current_class_index!=method_owner){bal_runtime_error("private method access denied.\\n");ast_runtime_error=1;return number_value(0);}
        return invoke_ast_callable(child_at(method,1),child_at(method,2),child_at(n,2),method_name,receiver.object,method_owner,0);
    }
if(n->kind==BAL_N_MEMBER){
        BalAstNode *base_node=child_at(n,0);char property[100];token_text(child_at(n,1)->token,property,sizeof(property));
        if(base_node&&base_node->kind==BAL_N_IDENTIFIER){char class_name[100];token_text(base_node->token,class_name,sizeof(class_name));int ci=class_index(class_name);if(ci>=0){int owner=-1;int index=static_property_owner(ci,property,&owner);if(index<0){bal_runtime_error("class '%s' has no static property '%s'.\\n",class_name,property);ast_runtime_error=1;return number_value(0);}AstProperty *field=&ast_classes[owner].static_properties[index];if(field->is_private&&ast_current_class_index!=field->owner_class){bal_runtime_error("private static property access denied.\\n");ast_runtime_error=1;return number_value(0);}return field->value;}}
        AstValue base=eval(base_node);
        if(ast_runtime_error)return number_value(0);
        if(!base.is_object||!base.object){bal_runtime_error("property access requires an object or class static property.\\n");ast_runtime_error=1;return number_value(0);}
        int index=object_property_index(base.object,property);
        if(index<0){bal_runtime_error("object '%s' has no property '%s'.\\n",base.object->class_name,property);ast_runtime_error=1;return number_value(0);}
        AstProperty *field=&base.object->properties[index];if(field->is_private&&ast_current_class_index!=field->owner_class){bal_runtime_error("private property access denied.\\n");ast_runtime_error=1;return number_value(0);}
        return base.object->properties[index].value;
    }
    if(n->kind==BAL_N_INDEX){
        AstValue base=eval(child_at(n,0)); AstValue ix=eval(child_at(n,1));
        if(!base.is_array||!base.array||ix.is_string||ix.number<0||(int)ix.number!=ix.number||(int)ix.number>=base.array->count){
            bal_runtime_error("array index is out of range or invalid.\n");ast_runtime_error=1;return number_value(0);
        }
        return base.array->items[(int)ix.number];
    }
    if(n->kind==BAL_N_IDENTIFIER){char b[100];token_text(n->token,b,sizeof(b));if(strcmp(b,"super")==0){int ti=variable_index("this");if(ast_super_class_index<0||ti<0||!ast_vars[ti].value.is_object){bal_runtime_error("super is only available inside a class method with a parent class.\\n");ast_runtime_error=1;return number_value(0);}AstValue value=ast_vars[ti].value;value.is_super=1;return value;}int i=variable_index(b);if(i<0){bal_runtime_error("unknown variable '%s'.\n",b);ast_runtime_error=1;return number_value(0);}return ast_vars[i].value;}
    if(n->kind==BAL_N_CALL)return eval_call(n);
    if(n->kind==BAL_N_UNARY){AstValue v=eval(child_at(n,0));if(v.is_string){bal_runtime_error("unary operator requires a number.\n");ast_runtime_error=1;return number_value(0);}return number_value(n->token.type==BAL_T_MINUS?-v.number:v.number);}
    if(n->kind==BAL_N_BINARY){
        AstValue a=eval(child_at(n,0)), b=eval(child_at(n,1)); if(ast_runtime_error)return number_value(0);
        if(a.is_string||b.is_string){bal_runtime_error("operators currently require numeric operands.\n");ast_runtime_error=1;return number_value(0);}
        switch(n->token.type){
            case BAL_T_PLUS:return number_value(a.number+b.number);
            case BAL_T_MINUS:return number_value(a.number-b.number);
            case BAL_T_STAR:return number_value(a.number*b.number);
            case BAL_T_SLASH:if(b.number==0){bal_runtime_error("division by zero.\n");ast_runtime_error=1;return number_value(0);}return number_value(a.number/b.number);
            case BAL_T_EQUAL:return number_value(a.number==b.number);
            case BAL_T_NOT_EQUAL:return number_value(a.number!=b.number);
            case BAL_T_GREATER:return number_value(a.number>b.number);
            case BAL_T_GREATER_EQUAL:return number_value(a.number>=b.number);
            case BAL_T_LESS:return number_value(a.number<b.number);
            case BAL_T_LESS_EQUAL:return number_value(a.number<=b.number);
            default:break;
        }
    }
    bal_runtime_error("invalid expression node.\n");ast_runtime_error=1;return number_value(0);
}
static int bal_register_ast_functions(BalAstNode *root) {
    for(BalAstNode*n=root?root->child:NULL;n;n=n->next) if(n->kind==BAL_N_FUNCTION) {
        if(n->visibility==1||n->is_static){bal_runtime_error("private/static functions are only valid inside classes.\\n");return 0;}
        if(ast_function_count>=AST_MAX_FUNCTIONS){bal_runtime_error("function limit exceeded.\n");return 0;}
        BalAstNode *name=child_at(n,0),*params=child_at(n,1),*body=child_at(n,2);char b[100];token_text(name->token,b,sizeof(b));
        for(int i=0;i<ast_function_count;i++) if(strcmp(ast_functions[i].name,b)==0){bal_runtime_error("duplicate function '%s'.\n",b);return 0;}
        ast_functions[ast_function_count].params=params;ast_functions[ast_function_count].body=body;
        snprintf(ast_functions[ast_function_count].name,sizeof(ast_functions[ast_function_count].name),"%s",b);ast_function_count++;
    }
    return 1;
}
static int bal_register_ast_classes(BalAstNode *root) {
    for(BalAstNode *n=root?root->child:NULL;n;n=n->next) if(n->kind==BAL_N_INTERFACE){
        char name[100];token_text(child_at(n,0)->token,name,sizeof(name));
        if(interface_index(name)>=0){bal_runtime_error("duplicate interface '%s'.\\n",name);return 0;}
        if(ast_interface_count>=AST_MAX_CLASSES){bal_runtime_error("interface limit exceeded.\\n");return 0;}
        ast_interfaces[ast_interface_count].body=child_at(n,1);
        snprintf(ast_interfaces[ast_interface_count++].name,100,"%s",name);
        for(BalAstNode *m=child_at(n,1)->child;m;m=m->next)if(m->kind!=BAL_N_FUNCTION){bal_runtime_error("interfaces may only declare methods.\\n");return 0;}
    }
    for (BalAstNode *n = root ? root->child : NULL; n; n = n->next) {
        if (n->kind != BAL_N_CLASS) continue;
        BalAstNode *name_node = child_at(n, 0);
        BalAstNode *second = child_at(n, 1);
        int has_parent = second && second->kind == BAL_N_IDENTIFIER;
        BalAstNode *parent_node = has_parent ? second : NULL;
        /* append() omits NULL children, so classes without "extends" have
           interfaces at child 1 and body at child 2. */
        BalAstNode *interfaces_node = has_parent ? child_at(n, 2) : second;
        BalAstNode *body = has_parent ? child_at(n, 3) : child_at(n, 2);
        char name[100];
        token_text(name_node->token, name, sizeof(name));
        char parent[100] = "";
        if (parent_node) {
            token_text(parent_node->token, parent, sizeof(parent));
            if (class_index(parent) < 0) { bal_runtime_error("parent class '%s' must be declared before class '%s'.\n", parent, name); return 0; }
        }
        for (int i = 0; i < ast_class_count; i++) {
            if (strcmp(ast_classes[i].name, name) == 0) {
                bal_runtime_error("duplicate class '%s'.\n", name);
                return 0;
            }
        }
        if (ast_class_count >= AST_MAX_CLASSES) {
            bal_runtime_error("class limit exceeded.\n");
            return 0;
        }
        snprintf(ast_classes[ast_class_count].name, sizeof(ast_classes[ast_class_count].name), "%s", name);
        snprintf(ast_classes[ast_class_count].parent, sizeof(ast_classes[ast_class_count].parent), "%s", parent);
        ast_classes[ast_class_count].is_abstract=n->is_abstract;
        for(BalAstNode *it=interfaces_node?interfaces_node->child:NULL;it;it=it->next){char iname[100];token_text(it->token,iname,sizeof(iname));if(interface_index(iname)<0){bal_runtime_error("unknown interface '%s'.\\n",iname);return 0;}if(ast_classes[ast_class_count].interface_count>=16){bal_runtime_error("class interface limit exceeded.\\n");return 0;}snprintf(ast_classes[ast_class_count].interfaces[ast_classes[ast_class_count].interface_count++],100,"%s",iname);}
        for(BalAstNode *member=body?body->child:NULL;member;member=member->next)if((member->visibility||member->is_static)&&(member->kind!=BAL_N_LET&&member->kind!=BAL_N_FUNCTION)){bal_runtime_error("visibility modifier only applies to class fields and methods.\\n");return 0;}
        ast_classes[ast_class_count].body = body;
        int registered_class=ast_class_count++;
        for(BalAstNode *member=body?body->child:NULL;member;member=member->next){
            if(member->is_static&&member->kind==BAL_N_LET){
                char property_name[100];token_text(child_at(member,0)->token,property_name,sizeof(property_name));
                AstValue initial=eval(child_at(member,1));if(ast_runtime_error)return 0;
                AstClass *klass=&ast_classes[registered_class];int pi=static_property_index(klass,property_name);
                if(pi<0){if(klass->static_property_count>=128){bal_runtime_error("static property limit exceeded.\\n");return 0;}pi=klass->static_property_count++;memset(&klass->static_properties[pi],0,sizeof(AstProperty));snprintf(klass->static_properties[pi].name,sizeof(klass->static_properties[pi].name),"%s",property_name);}
                klass->static_properties[pi].value=initial;klass->static_properties[pi].is_private=member->visibility==1;klass->static_properties[pi].owner_class=registered_class;
            }
        }
    }
    for(int ci=0;ci<ast_class_count;ci++)if(!ast_classes[ci].is_abstract){
        for(int ai=0;ai<ast_classes[ci].interface_count;ai++){
            int ii=interface_index(ast_classes[ci].interfaces[ai]);BalAstNode *ib=ast_interfaces[ii].body;
            for(BalAstNode *req=ib?ib->child:NULL;req;req=req->next){
                char mn[100];token_text(child_at(req,0)->token,mn,sizeof(mn));BalAstNode *impl=class_method_from(ci,mn,NULL);
                int need=0,have=0;for(BalAstNode *p=child_at(req,1)->child;p;p=p->next)need++;
                if(impl)for(BalAstNode *p=child_at(impl,1)->child;p;p=p->next)have++;
                if(!impl||need!=have){bal_runtime_error("class '%s' does not implement interface method '%s'.\\n",ast_classes[ci].name,mn);return 0;}
            }
        }
        for(int owner=ci;owner>=0;owner=ast_classes[owner].parent[0]?class_index(ast_classes[owner].parent):-1)
            for(BalAstNode *m=ast_classes[owner].body?ast_classes[owner].body->child:NULL;m;m=m->next)if(m->kind==BAL_N_FUNCTION&&m->is_abstract){
                char mn[100];token_text(child_at(m,0)->token,mn,sizeof(mn));if(!class_method_from(ci,mn,NULL)){bal_runtime_error("class '%s' does not implement abstract method '%s'.\\n",ast_classes[ci].name,mn);return 0;}
            }
    }
    return 1;
}
static int load_module(const char *path) {
    if(!path||!*path){bal_runtime_error("import path cannot be empty.\n");return 0;}
    for(int i=0;i<ast_module_count;i++) if(strcmp(ast_module_paths[i],path)==0) return 1;
    if(ast_module_count>=AST_MAX_MODULES||ast_import_depth>=32){bal_runtime_error("module limit or import depth exceeded.\n");return 0;}
    FILE *f=fopen(path,"rb"); if(!f){bal_runtime_error("could not import module '%s'.\n",path);return 0;}
    if(fseek(f,0,SEEK_END)!=0){fclose(f);bal_runtime_error("could not seek module '%s'.\n",path);return 0;}
    long size=ftell(f); if(size<0||size>1024*1024||fseek(f,0,SEEK_SET)!=0){fclose(f);bal_runtime_error("module '%s' exceeds the 1 MB limit.\n",path);return 0;}
    char *source=calloc((size_t)size+1,1); if(!source){fclose(f);bal_runtime_error("out of memory loading module.\n");return 0;}
    size_t got=fread(source,1,(size_t)size,f); int close_status=fclose(f);
    if(got!=(size_t)size||close_status!=0){free(source);bal_runtime_error("could not read module '%s'.\n",path);return 0;}
    BalTokenList tokens; BalLexError le; if(!bal_lex(source,&tokens,&le)){free(source);bal_runtime_error("module lexer error at %d:%d: %s\n",le.line,le.column,le.message);return 0;}
    BalAstNode *root=NULL; BalParseError pe; if(!bal_parse(&tokens,&root,&pe)){bal_tokens_free(&tokens);free(source);bal_runtime_error("module parser error at %d:%d: %s\n",pe.line,pe.column,pe.message);return 0;}
    bal_tokens_free(&tokens); int slot=ast_module_count++;
    ast_module_paths[slot]=malloc(strlen(path)+1); if(!ast_module_paths[slot]){ast_module_count--;bal_ast_free(root);free(source);bal_runtime_error("out of memory storing module path.\n");return 0;}
    strcpy(ast_module_paths[slot],path); ast_module_sources[slot]=source; ast_module_roots[slot]=root;
    ast_import_depth++; int ok=bal_register_ast_classes(root); if(ok)ok=bal_register_ast_functions(root); if(ok)execute(root); ast_import_depth--;
    return ok&&!ast_runtime_error;
}
static void execute(BalAstNode *n) {
    if(!n||ast_runtime_error||ast_returning||ast_breaking||ast_continuing)return;
    if(n->kind==BAL_N_PROGRAM||n->kind==BAL_N_BLOCK){for(BalAstNode*s=n->child;s&&!ast_runtime_error&&!ast_returning;s=s->next)execute(s);return;}
    if(n->kind==BAL_N_FUNCTION||n->kind==BAL_N_CLASS||n->kind==BAL_N_INTERFACE)return;
    if(n->kind==BAL_N_IMPORT){
    BalAstNode *import_child=child_at(n,0);

    if(!import_child){
        bal_runtime_error("import node has no path child.\n");
        return;
    }

    char path[512];
    token_text(import_child->token,path,sizeof(path));

    size_t len=strlen(path);
    if(len>=2){
        path[len-1]='\0';
        memmove(path,path+1,len-1);
    }

    load_module(path);
    return;
}
    if(n->kind==BAL_N_TRY_CATCH){
        ast_runtime_error=0; ast_error_message[0]='\0';
        execute(child_at(n,0));
        if(ast_runtime_error){
            char caught[sizeof(ast_error_message)];
            snprintf(caught,sizeof(caught),"%s",ast_error_message[0]?ast_error_message:"Runtime error");
            ast_runtime_error=0; ast_error_message[0]='\0';
            BalAstNode *name_node=child_at(n,1); char name[100]; token_text(name_node->token,name,sizeof(name));
            variable_set(name,string_value(caught));
            execute(child_at(n,2));
        }
        return;
    }
    if(n->kind==BAL_N_EXPRESSION){(void)eval(child_at(n,0));return;}
    if(n->kind==BAL_N_LET){
        if(n->visibility==1||n->is_static){bal_runtime_error("private/static fields are only valid inside classes.\\n");ast_runtime_error=1;return;}
        BalAstNode *name_node=child_at(n,0),*value_node=child_at(n,1);
        char name[100]; token_text(name_node->token,name,sizeof(name));
        variable_set(name,eval(value_node)); return;
    }
    if(n->kind==BAL_N_ASSIGN){
        char name[100]; token_text(n->token,name,sizeof(name));
        if(variable_index(name)<0){bal_runtime_error("cannot assign to unknown variable '%s'.\n",name);ast_runtime_error=1;return;}
        AstValue value=eval(child_at(n,0));if(!ast_runtime_error)variable_set(name,value);return;
    }
    if(n->kind==BAL_N_MEMBER_ASSIGN){
        BalAstNode *target=child_at(n,0),*base_node=child_at(target,0);char property[100];token_text(child_at(target,1)->token,property,sizeof(property));
        if(base_node&&base_node->kind==BAL_N_IDENTIFIER){char class_name[100];token_text(base_node->token,class_name,sizeof(class_name));int ci=class_index(class_name);if(ci>=0){int owner=-1;int index=static_property_owner(ci,property,&owner);if(index<0){bal_runtime_error("class '%s' has no static property '%s'.\\n",class_name,property);ast_runtime_error=1;return;}AstProperty *field=&ast_classes[owner].static_properties[index];if(field->is_private&&ast_current_class_index!=field->owner_class){bal_runtime_error("private static property write denied.\\n");ast_runtime_error=1;return;}AstValue value=eval(child_at(n,1));if(!ast_runtime_error)field->value=value;return;}}
        AstValue base=eval(base_node);
        if(ast_runtime_error)return;
        if(!base.is_object||!base.object){bal_runtime_error("property assignment requires an object or class static property.\\n");ast_runtime_error=1;return;}
        int pi=object_property_index(base.object,property);if(pi>=0&&base.object->properties[pi].is_private&&ast_current_class_index!=base.object->properties[pi].owner_class){bal_runtime_error("private property write denied.\\n");ast_runtime_error=1;return;}
        AstValue value=eval(child_at(n,1));if(!ast_runtime_error)object_property_set(base.object,property,value);return;
    }
    if(n->kind==BAL_N_INDEX_ASSIGN){
        BalAstNode *target=child_at(n,0),*value_node=child_at(n,1);
        if(!target||target->kind!=BAL_N_INDEX){bal_runtime_error("invalid array assignment target.\n");ast_runtime_error=1;return;}
        AstValue base=eval(child_at(target,0)),ix=eval(child_at(target,1));
        if(ast_runtime_error)return;
        if(!base.is_array||!base.array||ix.is_string||ix.number<0||(int)ix.number!=ix.number||(int)ix.number>=base.array->count){
            bal_runtime_error("array assignment index is out of range or invalid.\n");ast_runtime_error=1;return;
        }
        AstValue value=eval(value_node);if(!ast_runtime_error)base.array->items[(int)ix.number]=value;return;
    }
    if(n->kind==BAL_N_SHOW){AstValue v=eval(child_at(n,0));if(!ast_runtime_error){
        if(v.is_array&&v.array){printf("[");for(int i=0;i<v.array->count;i++){if(i)printf(", ");printf("%s",v.array->items[i].text);}printf("]\n");}
        else if(v.is_map&&v.map){printf("{");for(int i=0;i<v.map->count;i++){if(i)printf(", ");printf("%s: %s",v.map->items[i].key,v.map->items[i].value.text);}printf("}\n");}
        else printf("%s\n",v.text);
    }return;}
    if(n->kind==BAL_N_RETURN){if(ast_call_depth==0){bal_runtime_error("return is only valid inside a function.\n");ast_runtime_error=1;return;}ast_return_value=eval(child_at(n,0));if(!ast_runtime_error)ast_returning=1;return;}
    if(n->kind==BAL_N_BREAK||n->kind==BAL_N_CONTINUE){if(ast_loop_depth<=0){bal_runtime_error("%s is only valid inside a loop.\n",n->kind==BAL_N_BREAK?"break":"continue");ast_runtime_error=1;return;}if(n->kind==BAL_N_BREAK)ast_breaking=1;else ast_continuing=1;return;}
    if(n->kind==BAL_N_IF){AstValue c=eval(child_at(n,0));if(ast_runtime_error)return;if(!c.is_string&&c.number!=0)execute(child_at(n,1));else if(child_at(n,2))execute(child_at(n,2));return;}
    if(n->kind==BAL_N_WHILE){int iterations=0;ast_loop_depth++;while(!ast_runtime_error&&!ast_returning&&!ast_breaking){AstValue c=eval(child_at(n,0));if(c.is_string||c.number==0)break;if(++iterations>100000){bal_runtime_error("loop iteration limit exceeded.\n");ast_runtime_error=1;break;}ast_continuing=0;execute(child_at(n,1));if(ast_continuing)ast_continuing=0;}ast_loop_depth--;ast_breaking=ast_continuing=0;return;}
    if(n->kind==BAL_N_FOR){
        BalAstNode *var_node=child_at(n,0), *iterable=child_at(n,1);
        char var_name[100]; token_text(var_node->token,var_name,sizeof(var_name));
        if(iterable && iterable->kind==BAL_N_RANGE){
            AstValue first=eval(child_at(iterable,0)), last=eval(child_at(iterable,1));
            if(ast_runtime_error)return;
            if(first.is_string||last.is_string||(int)first.number!=first.number||(int)last.number!=last.number){
                bal_runtime_error("range endpoints must be whole numbers.\n");ast_runtime_error=1;return;
            }
            long start=(long)first.number, end=(long)last.number, step=start<=end?1:-1;
            unsigned long iterations=0;
            ast_loop_depth++;
            for(long value=start;!ast_runtime_error&&!ast_returning&&!ast_breaking&&(step>0?value<=end:value>=end);value+=step){
                if(++iterations>100000){bal_runtime_error("loop iteration limit exceeded.\n");ast_runtime_error=1;break;}
                ast_continuing=0; variable_set(var_name,number_value((double)value)); execute(child_at(n,2)); if(ast_continuing)ast_continuing=0;
            }
            ast_loop_depth--; ast_breaking=ast_continuing=0;
            return;
        }
        AstValue collection=eval(iterable);
        if(ast_runtime_error)return;
        if(!collection.is_array||!collection.array){bal_runtime_error("for-in requires an array or numeric range.\n");ast_runtime_error=1;return;}
        ast_loop_depth++;
        for(int i=0;i<collection.array->count&&!ast_runtime_error&&!ast_returning&&!ast_breaking;i++){
            if(i>=100000){bal_runtime_error("loop iteration limit exceeded.\n");ast_runtime_error=1;break;}
            ast_continuing=0; variable_set(var_name,collection.array->items[i]); execute(child_at(n,2)); if(ast_continuing)ast_continuing=0;
        }
        ast_loop_depth--; ast_breaking=ast_continuing=0;
        return;
    }
    bal_runtime_error("unsupported statement node.\n");ast_runtime_error=1;
}
void bal_runtime_shutdown(void) {
    /* Module ASTs belong to the parser allocator, not the runtime arena. */
    for (int i = 0; i < ast_module_count; i++) {
        if (ast_module_roots[i]) bal_ast_free(ast_module_roots[i]);
        ast_module_roots[i] = NULL;
        if (ast_module_paths[i]) free(ast_module_paths[i]);
        if (ast_module_sources[i]) free(ast_module_sources[i]);
        ast_module_paths[i] = NULL;
        ast_module_sources[i] = NULL;
    }
    ast_module_count = 0;
    ast_import_depth = 0;
    runtime_release_all();

    memset(ast_vars, 0, sizeof(ast_vars));
    memset(ast_functions, 0, sizeof(ast_functions));
    memset(ast_classes, 0, sizeof(ast_classes));
    memset(ast_interfaces, 0, sizeof(ast_interfaces));
    ast_var_count = ast_function_count = ast_class_count = ast_interface_count = 0;
    ast_object_count = 0;
    ast_returning = ast_call_depth = ast_runtime_error = 0;
    ast_super_class_index = ast_current_class_index = -1;
    ast_breaking = ast_continuing = ast_loop_depth = 0;
    ast_error_message[0] = '\0';
    ast_return_value = number_value(0);
}

void bal_runtime_init(void) {
    bal_runtime_shutdown();
    memset(ast_vars,0,sizeof(ast_vars));memset(ast_functions,0,sizeof(ast_functions));memset(ast_classes,0,sizeof(ast_classes));memset(ast_interfaces,0,sizeof(ast_interfaces));
    ast_var_count=ast_function_count=ast_class_count=ast_interface_count=ast_returning=ast_call_depth=ast_runtime_error=0;
    ast_object_count=0;ast_super_class_index=-1;ast_current_class_index=-1;
    ast_breaking=ast_continuing=ast_loop_depth=0;
    ast_module_count=ast_import_depth=0;
    memset(ast_module_paths,0,sizeof(ast_module_paths));memset(ast_module_sources,0,sizeof(ast_module_sources));memset(ast_module_roots,0,sizeof(ast_module_roots));
    ast_error_message[0]='\0';
    ast_return_value=number_value(0);
}
int bal_execute_ast_session(BalAstNode *root) {
    ast_runtime_error=0; ast_returning=0; ast_error_message[0]='\0';
    if(!bal_register_ast_classes(root))return 0;
    if(!bal_register_ast_functions(root))return 0;
    execute(root);
    return !ast_runtime_error;
}
int bal_execute_ast(BalAstNode *root) {
    bal_runtime_init();
    return bal_execute_ast_session(root);
}
