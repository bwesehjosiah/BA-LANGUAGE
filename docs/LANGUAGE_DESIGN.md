# BA LANGUAGE — Language Design

**Name:** BA LANGUAGE  
**Abbreviation:** BAL  
**Creator:** Boi Achiver  
**File extension:** `.bal`  
**Principle:** Imagine. Code. Build. Achieve.

BA LANGUAGE is intended to be an independent, general-purpose programming language. Its syntax and runtime should be designed around reusable language features, not around individual applications.

## Design principles

1. **General-purpose first** — application code should be written in BAL; the compiler must not contain application-specific behavior.
2. **Small, consistent syntax** — language constructs should be predictable and easy to learn.
3. **Composable features** — functions, expressions, types, modules, and libraries should work together.
4. **Portable runtime** — the same BAL program should behave consistently in the native interpreter/compiler and supported online runtime.
5. **Useful errors** — diagnostics should identify the source location and explain how to fix a problem.
6. **Open development** — document decisions, provide examples and tests, and welcome contributions.

## Current implementation baseline

The current C implementation provides an early interpreter with:

- `show(...)` output
- `let` declarations
- numeric expressions with addition, subtraction, multiplication, and division
- numeric variable reassignment
- `if/else` and `while` blocks
- comments beginning with `#`
- a basic interactive prompt

This is an early foundation, not yet a complete general-purpose language. Features listed below are goals and must not be described as implemented until tests prove them.

## Language roadmap

### 1. Core language semantics
- **Implemented (early):** user-defined functions, up to 10 numeric parameters, numeric return values, nested calls in expressions, and function-local variable restoration
- **Implemented (early):** lexical tokenization for identifiers, keywords, numbers, strings, operators, punctuation, comments, and source locations\n- A proper syntax parser and AST, including expression precedence and grouping
- Boolean values and logical operators
- Clear syntax and runtime diagnostics with line and column information
- Predictable variable and scope rules

### 2. Standard library
- A standard math library, including constants and common mathematical functions
- String and collection utilities
- File and input/output APIs
- Date/time and other broadly useful utilities

Libraries should provide functionality through documented APIs. The compiler should implement language semantics; it should not grow a special case for every application.

### 3. Types and data
- A documented type system
- Arrays and maps
- Structs or equivalent user-defined data types
- Safe conversion and validation rules

### 4. Modules and packages
- Import/export syntax
- A standard module format
- Package registry and dependency versioning
- Reproducible builds

### 5. Developer experience
- A stable command-line interface
- Formatter and linter
- Language server support for editor completion and diagnostics
- Debugging and test tooling
- Cross-platform installation instructions

### 6. Runtime and compilation
- Native builds for supported operating systems
- WebAssembly runtime for the online playground
- Consistent conformance tests across runtimes
- Performance benchmarks and memory-safety testing

## Proposed syntax direction

These are design examples, not claims about current support:

```bal
let radius = 7
let area = PI * radius * radius
show(area)
```

```bal
function square(number) {
    return number * number
}

show(square(5))
```

```bal
import math

show(math.sqrt(144))
```

The final syntax should be confirmed through implementation, examples, and tests before it becomes a stable language guarantee.

## Release discipline

- Keep a changelog for every release.
- Add regression tests for every new language feature and bug fix.
- Mark features as **implemented**, **experimental**, or **planned**.
- Keep the native runtime and WebAssembly playground behavior aligned.
- Use semantic versioning once compatibility guarantees are established.

## Immediate engineering priority

The native file runner now parses BAL source into an AST and executes that AST through a separate runtime module. The earlier line-based executor remains only for the basic interactive prompt and should be migrated next. The AST runtime is an early implementation: it currently supports numeric operations and comparisons, string literals and values, variables, if/else, while loops, function calls, and returns. Function and variable limits are implementation safeguards, not permanent language design decisions. Expand regression coverage before declaring the runtime stable. Applications such as calculators should be written in BAL rather than hardcoded into the compiler.
