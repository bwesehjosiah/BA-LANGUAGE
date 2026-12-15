# BA LANGUAGE — Language Design

**Name:** BA LANGUAGE  
**Abbreviation:** BAL  
**Creator:** Boi Achiver  
**File extension:** .bal  
**Principle:** Imagine. Code. Build. Achieve.

BA LANGUAGE is an independent, general-purpose programming language. Its syntax and runtime are designed around reusable language features, not individual applications. The implementation is currently written in C and uses a lexer, recursive-descent parser, AST and AST runtime.

## Design principles

1. **General-purpose first** — application behavior belongs in BAL programs and libraries, not hardcoded compiler branches.
2. **Small, consistent syntax** — constructs should be predictable and composable.
3. **Composable semantics** — functions, expressions, collections, modules and objects should work together.
4. **Portable behavior** — supported platforms should pass the same language conformance tests.
5. **Useful diagnostics** — errors should identify the source location and explain the problem.
6. **Memory safety** — allocation, ownership, bounds and cleanup must be explicit and testable.
7. **Release discipline** — every feature needs documentation, examples and regression coverage.

## Implemented capabilities

The current native AST runtime includes:

- Lexer with source line/column positions, strings, comments, operators, punctuation and language keywords.
- Recursive-descent parser and AST execution for source files and the interactive REPL.
- Numeric and string values, arithmetic, comparisons, variables, assignment and output.
- Functions, parameters, return values, nested calls and local-variable restoration.
- Conditional and while loops; for-in and inclusive ascending/descending numeric ranges.
- break and continue, including nested loop handling.
- Arrays, indexing, mutation, push, pop and length.
- String-keyed maps with map, set, get, has_key and keys.
- Math, string and type-conversion built-ins.
- Interactive input(), file read/write/append, and try/catch error handling.
- Quoted-path module imports with nested import support and duplicate-load protection.
- Classes, objects, constructors, this, methods, inheritance, overriding and super.
- Public/private members, static members, interfaces and abstract classes.

These capabilities are covered by individual shell regression tests in tests/. Implementation limits such as maximum collection sizes and recursion/import depths are safeguards, not permanent language-design guarantees.

## Known gaps and planned work

### Core language and semantics
- Define and document a complete value/type model, including booleans and null/nil.
- Add logical operators and clearly specified operator precedence.
- Specify lexical scope, shadowing, parameter binding and mutation behavior consistently.
- Improve syntax/runtime diagnostics with filename, line, column and source excerpts.
- Add systematic tests for malformed programs, boundary conditions and runtime cleanup.

### Runtime quality
- Audit memory ownership and cleanup across arrays, maps, strings, objects, modules and error paths.
- Remove avoidable fixed-size limits or make limits explicit, checked and configurable.
- Add sanitizer and fuzz testing where supported.
- Define deterministic behavior for errors and resource exhaustion.

### Standard library and modules
- Document built-in signatures, accepted types, return values and failure behavior.
- Design module namespaces and explicit exports before adding package management.
- Add path handling that is predictable across operating systems.
- Keep application-specific features in libraries rather than compiler special cases.

### Developer experience
- Stable CLI options for running, checking and inspecting BAL source.
- Consistent REPL behavior with file execution.
- Formatter, linter, debugger and editor/LSP support.
- Installation and build instructions for Linux, macOS, Windows and Termux.

### Portability and performance
- Run the same conformance suite on supported platforms.
- Add benchmarks before making performance claims.
- Consider bytecode or another execution strategy only after semantics and runtime ownership are stable.
- Keep any WebAssembly or online playground runtime behavior aligned with native BAL.

## Proposed syntax direction

The following is a future design sketch, not a claim that the names or syntax are implemented:

~~~bal
const radius = 7
let area = PI * radius * radius
show(area)
~~~

A syntax proposal becomes part of the language only after design review, implementation, tests and documentation.

## Engineering workflow

For every improvement:

1. Inspect the existing implementation and identify the affected lexer, parser, AST, runtime and tests.
2. Write down expected syntax and semantics before coding.
3. Add a focused regression test, including invalid-input cases where relevant.
4. Implement the smallest coherent change.
5. Run the focused test and the full regression suite.
6. Check compiler warnings and use sanitizers when available.
7. Update examples, README and this design document.
8. Verify GitHub Actions for the exact commit.

## Immediate priority: hardening before major features

Before adding another large language feature, prioritize correctness and maintainability: reconcile documentation with actual behavior, ensure every implemented subsystem runs in CI, audit memory/resource cleanup, improve diagnostics, and test interactions between features. The goal is a reliable foundation rather than a longer feature checklist.
