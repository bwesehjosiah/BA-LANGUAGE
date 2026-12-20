#include "../compiler/bytecode_compiler.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int run_expression(const char *source, double expected) {
    BalTokenList tokens = {0};
    BalAstNode *root = NULL;
    BalParseError parse_error;
    BalBytecodeCompileError compile_error;
    BalBytecode program;
    BalVmResult result;
    BalLexError lex_error;

    if (!bal_lex(source, &tokens, &lex_error)) {
        fprintf(stderr, "lex failed: %s\n", lex_error.message);
        return 0;
    }
    if (!bal_parse(&tokens, &root, &parse_error)) {
        fprintf(stderr, "parse failed: %s\n", parse_error.message);
        bal_tokens_free(&tokens);
        return 0;
    }
    const BalAstNode *expression = root->child;
    if (!expression || expression->next || expression->kind != BAL_N_SHOW ||
        !expression->child || expression->child->next) {
        fprintf(stderr, "expected one show statement with one expression\n");
        bal_ast_free(root);
        bal_tokens_free(&tokens);
        return 0;
    }
    expression = expression->child;
    if (!bal_bytecode_compile_expression(expression, &program, &compile_error)) {
        fprintf(stderr, "compile failed: %s\n", compile_error.message);
        bal_ast_free(root);
        bal_tokens_free(&tokens);
        return 0;
    }
    int ok = bal_vm_execute(&program, &result) &&
             fabs(result.value - expected) < 1e-10;
    if (!ok) fprintf(stderr, "VM result mismatch for: %s (got %.12g)\n",
                     source, result.value);
    bal_ast_free(root);
    bal_tokens_free(&tokens);
    return ok;
}

static int rejects_expression(const char *source) {
    BalTokenList tokens = {0};
    BalAstNode *root = NULL;
    BalParseError parse_error;
    BalBytecodeCompileError compile_error;
    BalBytecode program;
    BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error)) return 0;
    if (!bal_parse(&tokens, &root, &parse_error)) {
        bal_tokens_free(&tokens);
        return 0;
    }
    const BalAstNode *statement = root->child;
    int rejected = statement && statement->kind == BAL_N_SHOW && statement->child &&
                   !bal_bytecode_compile_expression(statement->child, &program,
                                                     &compile_error);
    bal_ast_free(root);
    bal_tokens_free(&tokens);
    return rejected;
}

static int run_program(const char *source, double expected) {
    BalTokenList tokens = {0};
    BalAstNode *root = NULL;
    BalParseError parse_error;
    BalBytecodeCompileError compile_error;
    BalBytecode program;
    BalVmResult result;
    BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error)) return 0;
    if (!bal_parse(&tokens, &root, &parse_error)) {
        fprintf(stderr, "program parse failed: %s\n", parse_error.message);
        bal_tokens_free(&tokens);
        return 0;
    }
    int compiled = bal_bytecode_compile_program(root, &program, &compile_error);
    if (!compiled) fprintf(stderr, "program compile failed: %s\n", compile_error.message);
    int executed = compiled && bal_vm_execute(&program, &result);
    int ok = executed && fabs(result.value - expected) < 1e-10;
    if (!ok) fprintf(stderr, "program VM mismatch (got %.12g)\n", result.value);
    bal_ast_free(root);
    bal_tokens_free(&tokens);
    return ok;
}

static int rejects_program(const char *source) {
    BalTokenList tokens = {0};
    BalAstNode *root = NULL;
    BalParseError parse_error;
    BalBytecodeCompileError compile_error;
    BalBytecode program;
    BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error)) return 0;
    if (!bal_parse(&tokens, &root, &parse_error)) { bal_tokens_free(&tokens); return 0; }
    int rejected = !bal_bytecode_compile_program(root, &program, &compile_error);
    bal_ast_free(root);
    bal_tokens_free(&tokens);
    return rejected;
}

static int fails_program(const char *source) {
    BalTokenList tokens = {0}; BalAstNode *root = NULL; BalParseError parse_error;
    BalBytecodeCompileError compile_error; BalBytecode program; BalVmResult result; BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error)) return 0;
    if (!bal_parse(&tokens, &root, &parse_error)) { bal_tokens_free(&tokens); return 0; }
    int compiled = bal_bytecode_compile_program(root, &program, &compile_error);
    int failed = compiled && !bal_vm_execute(&program, &result);
    bal_ast_free(root); bal_tokens_free(&tokens); return failed;
}

static int run_string_program(const char *source, const char *expected) {
    BalTokenList tokens = {0}; BalAstNode *root = NULL; BalParseError parse_error;
    BalBytecodeCompileError compile_error; BalBytecode program; BalVmResult result; BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error)) return 0;
    if (!bal_parse(&tokens, &root, &parse_error)) { bal_tokens_free(&tokens); return 0; }
    int compiled = bal_bytecode_compile_program(root, &program, &compile_error);
    if (!compiled) fprintf(stderr, "string program compile failed: %s\n", compile_error.message);
    int ok = compiled && bal_vm_execute(&program, &result) && result.type == BAL_VM_STRING &&
             strcmp(result.string, expected) == 0;
    if (!ok) fprintf(stderr, "string program result mismatch (got '%s', type %d)\n", result.string, (int)result.type);
    bal_ast_free(root); bal_tokens_free(&tokens); return ok;
}

static int rejects_string_arithmetic(const char *source, const char *expected_error) {
    BalTokenList tokens = {0}; BalAstNode *root = NULL; BalParseError parse_error;
    BalBytecodeCompileError compile_error; BalBytecode program; BalVmResult result; BalLexError lex_error;
    if (!bal_lex(source, &tokens, &lex_error) || !bal_parse(&tokens, &root, &parse_error)) { bal_tokens_free(&tokens); return 0; }
    int ok = bal_bytecode_compile_program(root, &program, &compile_error) &&
             !bal_vm_execute(&program, &result) && strcmp(result.error, expected_error) == 0;
    bal_ast_free(root); bal_tokens_free(&tokens); return ok;
}

int main(void) {
    if (!run_expression("show(1 + 2 * 3)\n", 7.0)) return 1;
    if (!run_expression("show((8 - 3) * 2)\n", 10.0)) return 1;
    if (!run_expression("show(-4 + +6 / 2)\n", -1.0)) return 1;
    if (!run_expression("show(20 / (2 + 3))\n", 4.0)) return 1;
    if (!run_expression("show(1 < 2)\n", 1.0)) return 1;
    if (!rejects_expression("show(name + 2)\n")) return 1;
    if (!run_program("try {\n let value = 10 / 0\n} catch problem {\n show(42)\n}\n", 42.0)) { puts("bytecode division-by-zero catch failed"); return 1; }
    if (!run_program("try {\n show(7)\n} catch problem {\n show(99)\n}\n", 7.0)) { puts("bytecode non-error try path failed"); return 1; }
    if (!run_program("try {\n let value = 10 / 0\n} catch outer {\n try {\n let next = 4 / 0\n} catch inner {\n show(55)\n}\n}\n", 55.0)) { puts("bytecode nested catch failed"); return 1; }
    if (!run_program("function explode() {\n return 1 / 0\n}\ntry {\n let value = explode()\n} catch problem {\n show(88)\n}\n", 88.0)) { puts("bytecode function error propagation to catch failed"); return 1; }
    if (!run_program("function safe() {\n try {\n let value = 1 / 0\n } catch problem {\n let recovered = 5\n }\n return recovered\n}\nshow(safe())\n", 5.0)) { puts("bytecode function-local catch failed"); return 1; }
    if (!run_program("function early() {\n try {\n return 3\n } catch problem {\n return 9\n }\n}\nshow(early())\n", 3.0)) { puts("bytecode return from try cleanup failed"); return 1; }
    if (!run_program("import \"examples/modules/math.bal\"\nshow(square(9))\n", 81.0)) { puts("bytecode module function import failed"); return 1; }
    if (!run_program("import \"examples/modules/math.bal\"\nimport \"examples/modules/math.bal\"\nshow(add(20, 22))\n", 42.0)) { puts("bytecode duplicate module import failed"); return 1; }
    if (!run_program("import \"examples/modules/main.bal\"\nshow(square(9))\n", 81.0)) { puts("bytecode nested module import failed"); return 1; }
    if (!run_string_program("import \"examples/modules/main.bal\"\n", "Module import completed!")) { puts("bytecode imported module statements failed"); return 1; }
    if (!rejects_program("import \"missing-bytecode-module.bal\"\nshow(1)\n")) { puts("missing bytecode module was not rejected"); return 1; }
    if (!run_program("let x = 10\nlet y = 5\nx = x + y * 2\nshow(x)\n", 20.0)) return 1;
    if (!run_program("let total = 3\ntotal = total * total\nshow(total - 1)\n", 8.0)) return 1;
    if (!rejects_program("let x = 1\nshow(y)\n")) { puts("reject unknown local failed"); return 1; }
    if (!run_program("x = 3\nx = x + 4\nshow(x)\n", 7.0)) { puts("automatic variable assignment failed"); return 1; }
    if (!run_program("let x = 4\nif x > 2 {\n show(11)\n} else {\n show(22)\n}\n", 11.0)) return 1;
    if (!run_program("let x = 1\nwhile x < 4 {\n x = x + 1\n}\nshow(x)\n", 4.0)) return 1;
    if (!run_program("total = 0\nrepeat 4 {\n total = total + 3\n}\nshow(total)\n", 12.0)) { puts("repeat loop compilation failed"); return 1; }
    if (!run_program("__bal_temp_0 = 99\nrepeat 2 { __bal_temp_0 = __bal_temp_0 + 1 }\nshow(__bal_temp_0)\n", 101.0)) { puts("compiler temporary local name collision failed"); return 1; }
    if (!run_program("let total = 7\nrepeat 0 {\n total = 99\n}\nshow(total)\n", 7.0)) { puts("zero-count repeat failed"); return 1; }
    if (!run_program("function repeated_sum(n) {\n total = 0\n repeat n { total = total + 2 }\n return total\n}\nshow(repeated_sum(5))\n", 10.0)) { puts("repeat loop inside function failed"); return 1; }
    if (!fails_program("repeat 1.5 { show(1) }\nshow(0)\n")) { puts("fractional repeat count was accepted"); return 1; }
    if (!run_program("total = 0\nrepeat 6 {\n total = total + 1\n if total == 2 { continue }\n if total == 5 { break }\n}\nshow(total)\n", 5.0)) { puts("repeat break/continue failed"); return 1; }
    if (!run_program("counter = remember count = 0 {\n count = count + 1\n return count\n}\nshow(counter() + counter() + counter())\n", 6.0)) { puts("remember closure state persistence failed"); return 1; }
    if (!run_program("first = remember value = 0 {\n value = value + 1\n return value\n}\nsecond = remember value = 10 {\n value = value + 2\n return value\n}\nshow(first() + second() + first())\n", 15.0)) { puts("remember closures do not have isolated state"); return 1; }
    if (!run_program("counter = remember total = 4 {\n total = total * 2\n return total\n}\nshow(counter())\n", 8.0)) { puts("remember closure initial capture failed"); return 1; }
    if (!run_program("message = remember text = \"A\" {\n text = text + \"B\"\n return text\n}\nshow(message() == \"AB\")\n", 1.0)) { puts("remember closure string capture failed"); return 1; }
    if (!fails_program("counter = remember count = 0 {\n count = count + 1\n return count\n}\nshow(counter(1))\n")) { puts("remember closure accepted arguments"); return 1; }
    if (!run_program("i = 0\ntotal = 0\nwhile i < 6 {\n i = i + 1\n if i == 2 { continue }\n if i == 5 { break }\n total = total + i\n}\nshow(total)\n", 8.0)) { puts("while break/continue failed"); return 1; }
    if (!run_program("i = 0\ntotal = 0\nwhile i < 3 {\n i = i + 1\n j = 0\n while j < 3 {\n  j = j + 1\n  if j == 2 { break }\n  total = total + 1\n }\n}\nshow(total)\n", 3.0)) { puts("nested loop break scope failed"); return 1; }
    if (!rejects_program("break\nshow(1)\n")) { puts("break outside loop was accepted"); return 1; }
    if (!run_program("total = 0\nfor value in [2, 3, 4] { total = total + value }\nshow(total)\n", 9.0)) { puts("array for-in bytecode support failed"); return 1; }
    if (!run_program("total = 0\nfor value in 1..4 { total = total + value }\nshow(total)\n", 10.0)) { puts("ascending range bytecode support failed"); return 1; }
    if (!run_program("total = 0\nfor value in 4..1 { total = total + value }\nshow(total)\n", 10.0)) { puts("descending range bytecode support failed"); return 1; }
    if (!run_program("total = 0\nfor value in -2..2 { total = total + value }\nshow(total)\n", 0.0)) { puts("negative range bytecode support failed"); return 1; }
    if (!run_program("total = 0\nfor value in 1..6 {\n if value == 2 { continue }\n if value == 5 { break }\n total = total + value\n}\nshow(total)\n", 8.0)) { puts("range loop break/continue failed"); return 1; }
    if (!fails_program("for value in 1.5..3 { show(value) }\nshow(0)\n")) { puts("fractional range endpoints were accepted"); return 1; }
    if (!run_program("let x = 5\nif x == 4 {\n show(1)\n} else {\n show(9)\n}\n", 9.0)) return 1;
    if (!run_program("function square(x) {\n return x * x\n}\nshow(square(5))\n", 25.0)) return 1;
    if (!run_program("function combine(a, b) {\n return a * 10 + b\n}\nshow(combine(4, 2))\n", 42.0)) return 1;
    if (!run_program("function fact(n) {\n if n <= 1 {\n  return 1\n }\n return n * fact(n - 1)\n}\nshow(fact(5))\n", 120.0)) return 1;
    if (!rejects_program("function one(x) { return x }\nshow(one())\n")) { puts("reject wrong function arity failed"); return 1; }
    if (!rejects_program("function outer() {\n function inner() { return 1 }\n return 2\n}\nshow(outer())\n")) { puts("nested function declaration was not rejected clearly"); return 1; }
    if (!rejects_program("show(missing(2))\n")) { puts("reject unknown function failed"); return 1; }
    if (!run_string_program("show(\"BA\" + \" LANGUAGE\")\n", "BA LANGUAGE")) return 1;
    if (!run_string_program("let greeting = \"hello\"\nshow(greeting + \" world\")\n", "hello world")) return 1;
    if (!run_string_program("function echo(value) { return value }\nshow(echo(\"BAL\"))\n", "BAL")) return 1;
    if (!run_string_program("show(\"line\\nnext\")\n", "line\nnext")) return 1;
    if (!rejects_string_arithmetic("show(\"x\" - \"y\")\n", "arithmetic requires numbers (or two strings with +)")) return 1;
    if (!run_program("show(\"same\" == \"same\")\n", 1.0)) return 1;
    if (!run_program("let values = [10, 20, 30]\nshow(values[1])\n", 20.0)) return 1;
    if (!run_program("let values = [1, 2]\nvalues[0] = 9\nshow(values[0])\n", 9.0)) return 1;
    if (!run_program("let values = [[3, 4], [5, 6]]\nshow(values[1][0])\n", 5.0)) return 1;
    if (!run_program("function first(items) { return items[0] }\nshow(first([42, 7]))\n", 42.0)) return 1;
    if (!run_program("let values = [10, 20, 30, 40]\nshow(length(values))\n", 4.0)) return 1;
    if (!run_program("let values = [[1, 2], [3, 4, 5]]\nshow(length(values[1]))\n", 3.0)) return 1;
    if (!run_program("let values = []\nshow(length(values))\n", 0.0)) return 1;
    if (!run_program("values = [10, 20]\nvalues.add(30)\nshow(values[2])\n", 30.0)) { puts("array.add() bytecode support failed"); return 1; }
    if (!run_program("values = [10]\nshow(values.add(20))\n", 2.0)) { puts("array.add() return value failed"); return 1; }
    if (!run_program("values = [1, 2]\nvalues.remove(1)\nshow(values[0])\n", 2.0)) { puts("array.remove() mutation failed"); return 1; }
    if (!run_program("values = [10, 20, 30]\nvalues.append(40)\nvalues.remove(20)\nshow(length(values) + values[1])\n", 33.0)) { puts("array append/remove bytecode support failed"); return 1; }
    if (!run_program("values = [1, 2]\nshow(values.remove(9))\n", 0.0)) { puts("array.remove() missing-value result failed"); return 1; }
    if (!rejects_string_arithmetic("show(length(\"not an array\"))\n", "length() requires a valid array")) return 1;
    if (!run_program("let user = map()\nset(user, \"age\", 21)\nshow(get(user, \"age\"))\n", 21.0)) return 1;
    if (!run_program("let user = map()\nset(user, \"age\", 20)\nset(user, \"age\", 21)\nshow(get(user, \"age\"))\n", 21.0)) return 1;
    if (!run_program("let user = map()\nset(user, \"name\", \"Josiah\")\nshow(has_key(user, \"name\"))\n", 1.0)) return 1;
    if (!run_program("let user = map()\nshow(has_key(user, \"missing\"))\n", 0.0)) return 1;
    if (!run_program("let user = map()\nset(user, \"a\", 1)\nset(user, \"b\", 2)\nshow(length(keys(user)))\n", 2.0)) return 1;
    if (!run_string_program("let user = map()\nset(user, \"name\", \"Josiah\")\nshow(get(user, \"name\"))\n", "Josiah")) return 1;
    if (!run_program("let outer = map()\nlet inner = map()\nset(inner, \"score\", 99)\nset(outer, \"profile\", inner)\nshow(get(get(outer, \"profile\"), \"score\"))\n", 99.0)) return 1;
    if (!run_program("let user = object()\nset_property(user, \"age\", 21)\nshow(get_property(user, \"age\"))\n", 21.0)) return 1;
    if (!run_program("let user = object()\nset_property(user, \"name\", \"Josiah\")\nshow(has_property(user, \"name\"))\n", 1.0)) return 1;
    if (!run_program("let user = object()\nshow(has_property(user, \"missing\"))\n", 0.0)) return 1;
    if (!run_program("class User {\n let age = 21\n}\nlet user = User()\nshow(user.age)\n", 21.0)) return 1;
    if (!run_program("class User {\n let age = 0\n function init(value) { this.age = value }\n}\nlet user = User(34)\nshow(user.age)\n", 34.0)) return 1;
    if (!run_program("class Choice {\n let value = 0\n function init() { this.value = 10 }\n function init(number) { this.value = number }\n function init(number, extra) { this.value = number + extra }\n}\nlet a = Choice()\nlet b = Choice(20)\nlet c = Choice(30, 12)\nshow(a.value + b.value + c.value)\n", 72.0)) { puts("constructor overload dispatch failed"); return 1; }
    if (!rejects_program("class Choice {\n function init(number) { this.value = number }\n function init(number, extra) { this.value = number + extra }\n}\nlet choice = Choice(1, 2, 3)\nshow(1)\n")) { puts("invalid constructor overload arity was accepted"); return 1; }
    if (!run_program("class Parent {\n let value = 1\n function init(number) { this.value = number }\n}\nclass Child extends Parent {\n}\nlet child = Child(41)\nshow(child.value)\n", 41.0)) { puts("inherited constructor overload dispatch failed"); return 1; }
    if (!run_program("class Counter {\n let value = 4\n function add(amount) { this.value = this.value + amount }\n function read() { return this.value }\n}\nlet counter = Counter()\ncounter.add(6)\nshow(counter.read())\n", 10.0)) return 1;
    if (!run_program("class Base {\n let base = 2\n function init(value) { this.base = value }\n function base_score() { return this.base }\n}\nclass Child extends Base {\n let extra = 3\n function init(value) { super.init(value) }\n function total_score() { return super.base_score() + this.extra }\n}\nlet child = Child(10)\nshow(child.total_score())\n", 13.0)) return 1;
    if (!run_program("class Base {\n function sound() { return 1 }\n function speak() { return this.sound() }\n}\nclass Child extends Base {\n function sound() { return 2 }\n}\nlet base = Base()\nlet child = Child()\nshow(child.speak() * 100 + child.sound() * 10 + base.speak())\n", 221.0)) return 1;
    if (!run_program("class Parent {\n function score() { return 10 }\n}\nclass Child extends Parent {\n function score() { return super.score() + 5 }\n function report() { return this.score() }\n}\nlet child = Child()\nshow(child.report())\n", 15.0)) return 1;
    if (!run_program("class Parent {\n let inherited = 41\n function inherited_score() { return this.inherited }\n}\nclass Descendant extends Parent {\n let own = 1\n}\nlet value = Descendant()\nshow(value.inherited_score() + value.own)\n", 42.0)) return 1;
    if (!run_string_program("class Person {\n let name = \"Unknown\"\n function init(value) { this.name = value }\n function get_name() { return this.name }\n}\nlet person = Person(\"Josiah\")\nshow(person.get_name())\n", "Josiah")) return 1;
    if (!run_string_program("class User {\n let name = \"Josiah\"\n}\nlet user = User()\nshow(user.name)\n", "Josiah")) return 1;
    if (!run_program("class User {\n let age = 18\n}\nlet first = User()\nlet second = User()\nfirst.age = 25\nshow(second.age)\n", 18.0)) return 1;
    if (!rejects_program("class User {\n let age = 18\n}\nlet user = User(21)\nshow(user.age)\n")) return 1;
    if (!rejects_program("class User {\n function init(value) { this.age = value }\n}\nlet user = User()\nshow(user.age)\n")) return 1;
    if (!run_program("let user = object()\nset_property(user, \"age\", 21)\nshow(user.age)\n", 21.0)) return 1;
    if (!run_program("let user = object()\nuser.age = 22\nshow(user.age)\n", 22.0)) return 1;
    if (!run_program("let outer = object()\nlet inner = object()\nset_property(inner, \"score\", 99)\nset_property(outer, \"profile\", inner)\nshow(get_property(get_property(outer, \"profile\"), \"score\"))\n", 99.0)) return 1;
    if (!run_program("interface Printable {\n function print(value)\n}\nclass Report implements Printable {\n function print(value) { return value + 1 }\n}\nlet report = Report()\nshow(report.print(41))\n", 42.0)) { puts("interface implementation failed"); return 1; }
    if (!run_program("interface Scorable {\n function score()\n}\nclass Base {\n function score() { return 40 }\n}\nclass Child extends Base implements Scorable {\n}\nlet child = Child()\nshow(child.score() + 2)\n", 42.0)) { puts("inherited interface implementation failed"); return 1; }
    if (!rejects_program("interface Printable {\n function print(value)\n}\nclass Report implements Printable {\n}\nshow(1)\n")) { puts("missing interface method was accepted"); return 1; }
    if (!rejects_program("interface Printable {\n function print(value)\n}\nclass Report implements Printable {\n function print() { return 1 }\n}\nshow(1)\n")) { puts("wrong interface method arity was accepted"); return 1; }
    if (!run_program("class Calculator {\n static function add(a, b) { return a + b }\n}\nshow(Calculator.add(19, 23))\n", 42.0)) { puts("static method call failed"); return 1; }
    if (!run_program("class Parent {\n static function value() { return 40 }\n}\nclass Child extends Parent {\n}\nshow(Child.value() + 2)\n", 42.0)) { puts("inherited static method call failed"); return 1; }
    if (!fails_program("class Calculator {\n static function add(a, b) { return a + b }\n}\nlet calc = Calculator()\nshow(calc.add(1, 2))\n")) { puts("static method was callable through an instance"); return 1; }
    if (!run_program("class Counter {\n static let total = 40\n}\nCounter.total = Counter.total + 2\nshow(Counter.total)\n", 42.0)) { puts("static field read/write failed"); return 1; }
    if (!run_program("class First {\n static let value = 10\n}\nclass Second {\n static let value = 30\n}\nFirst.value = First.value + 2\nshow(First.value + Second.value)\n", 42.0)) { puts("static field isolation failed"); return 1; }
    if (!run_program("class Parent {\n static let shared = 40\n}\nclass Child extends Parent {\n}\nshow(Child.shared)\n", 40.0)) { puts("inherited static field read failed"); return 1; }
    if (!run_program("class Parent {\n static let shared = 40\n}\nclass Child extends Parent {\n}\nChild.shared = Child.shared + 2\nshow(Parent.shared)\n", 42.0)) { puts("inherited static field write did not update declaring storage"); return 1; }
    if (!run_program("class Parent {\n static let shared = 40\n}\nclass Child extends Parent {\n static let shared = 2\n}\nChild.shared = 5\nshow(Parent.shared + Child.shared)\n", 45.0)) { puts("child static field shadowing failed"); return 1; }
    if (!run_program("class Vault {\n private let secret = 40\n private function reveal() { return this.secret }\n function read() { return this.reveal() }\n}\nlet vault = Vault()\nshow(vault.read() + 2)\n", 42.0)) { puts("private member access inside declaring class failed"); return 1; }
    if (!fails_program("class Vault {\n private let secret = 40\n}\nlet vault = Vault()\nshow(vault.secret)\n")) { puts("private field read was allowed"); return 1; }
    if (!fails_program("class Vault {\n private let secret = 40\n}\nlet vault = Vault()\nvault.secret = 9\nshow(1)\n")) { puts("private field write was allowed"); return 1; }
    if (!fails_program("class Vault {\n private function reveal() { return 40 }\n}\nlet vault = Vault()\nshow(vault.reveal())\n")) { puts("private method call was allowed"); return 1; }
    if (!fails_program("class Vault {\n private static let secret = 40\n}\nshow(Vault.secret)\n")) { puts("private static field read was allowed"); return 1; }
    if (!fails_program("class Vault {\n private static function reveal() { return 40 }\n}\nshow(Vault.reveal())\n")) { puts("private static method call was allowed"); return 1; }
    if (!run_program("class Base {\n protected let score = 40\n protected function read_score() { return this.score }\n protected static let shared = 2\n protected static function shared_score() { return 40 }\n}\nclass Child extends Base {\n function total() { this.score = this.score + 1\n return this.read_score() +  Base.shared +  Base.shared_score() }\n}\nlet child = Child()\nshow(child.total())\n", 83.0)) { puts("protected members were not accessible from subclass"); return 1; }
    if (!fails_program("class Base {\n protected let score = 40\n}\nlet base = Base()\nshow(base.score)\n")) { puts("protected field read was allowed externally"); return 1; }
    if (!fails_program("class Base {\n protected let score = 40\n}\nlet base = Base()\nbase.score = 9\nshow(1)\n")) { puts("protected field write was allowed externally"); return 1; }
    if (!fails_program("class Base {\n protected function secret() { return 40 }\n}\nlet base = Base()\nshow(base.secret())\n")) { puts("protected method call was allowed externally"); return 1; }
    if (!fails_program("class Base {\n protected static let secret = 40\n}\nshow(Base.secret)\n")) { puts("protected static field read was allowed externally"); return 1; }
    if (!fails_program("class Base {\n protected static function secret() { return 40 }\n}\nshow(Base.secret())\n")) { puts("protected static method call was allowed externally"); return 1; }
    if (!fails_program("class Base {\n protected let score = 40\n}\nclass Unrelated {\n function read(other) { return other.score }\n}\nlet base = Base()\nlet other = Unrelated()\nshow(other.read(base))\n")) { puts("unrelated class accessed protected field"); return 1; }
    puts("BAL AST-to-bytecode compiler and local variable tests passed.");
    return 0;
}
