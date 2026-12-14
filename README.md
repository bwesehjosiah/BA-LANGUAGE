# BA LANGUAGE (BAL)

**BA LANGUAGE** is an independent, general-purpose programming language created by **Boi Achiver**.

**Imagine. Code. Build. Achieve.**

BAL is being developed as its own language, with a consistent syntax, runtime, standard library and developer tools. It is not intended to be a wrapper around another programming language.

## Current implementation

The early C interpreter currently supports:

- `show(...)` output
- `let` variable declarations
- Numeric expressions and variable reassignment
- `if/else` and `while` blocks
- Comments beginning with `#`\n- A lexer that creates source-positioned tokens and rejects unterminated strings or unknown characters
- A lexer, recursive-descent parser, and AST-driven file runtime\n- User-defined functions with up to 10 parameters
- Numeric `return` values
- Function calls inside expressions, including nested calls
- Local function variables and parameters restored after a function call

The AST runtime currently executes numeric expressions and comparisons, string literals and values, variables, assignments, branches, loops, function calls, and returns. The interactive prompt now uses the same lexer, parser, and AST runtime as source files. REPL variables persist between submissions, and multiline function and control-flow blocks are accepted. Collections, modules, imports, and a complete standard library remain future work.

## Example

```bal
function square(number) {
    return number * number
}

function add(left, right) {
    let total = left + right
    return total
}

let answer = add(square(4), 3)
show(answer)
```

Run it with the native interpreter/compiler:

```sh
clang compiler/main.c -o bal
./bal examples/functions.bal
```

Expected calculation output:

```text
19
30
```

## Tests

Run the current function regression test with:

```sh
sh tests/test_functions.sh
sh tests/test_ast_runtime.sh
sh tests/test_repl.sh
```

GitHub Actions runs this test on pushes and pull requests to `main`.

## Project roadmap

See [docs/LANGUAGE_DESIGN.md](docs/LANGUAGE_DESIGN.md) for the language principles, planned features, and release discipline.
