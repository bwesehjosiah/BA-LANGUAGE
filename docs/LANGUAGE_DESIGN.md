# BA LANGUAGE — Language Design

**Name:** BA LANGUAGE  
**Abbreviation:** BAL  
**Creator:** Boi Achiver  
**File extension:** .bal  
**Principle:** Imagine. Code. Build. Achieve.

BA LANGUAGE is an independent, general-purpose programming language. Its syntax and runtime are designed around reusable language features, not individual applications. The implementation is currently written in C and uses a lexer, recursive-descent parser, AST and AST runtime.

## Concise functions

BAL supports expression-bodied functions with the `=>` arrow. The expression is
returned automatically, making small functions shorter without changing the
semantics of ordinary block-bodied functions:

```bal
function square(number) => number * number
function add(a, b) => a + b

show(square(5))
show(add(10, 7))
```

Use a normal `{ ... }` function body when a function needs multiple statements.

## Friendly everyday syntax

BAL keeps `let` available, but also permits automatic variable creation with a
plain assignment:

```bal
name = "Josiah"
age = 21
```

A `repeat` block executes a fixed number of times. Its count must be a whole
number from 0 through 100000, and normal `break`, `continue`, and `return`
control flow applies:

```bal
repeat 3 {
    show("Hello BAL")
}
```

Arrays support readable mutation methods. `add` (also `append`) adds one value;
`remove` deletes the first matching value and returns 1 when it removes an item
or 0 when no match exists:

```bal
numbers = [10, 20, 30]
numbers.add(40)
numbers.remove(20)
show(numbers)
```

A `remember` expression creates a stateful, zero-argument callable. It retains
one explicitly named mutable value between calls:

```bal
counter = remember count = 0 {
    count = count + 1
    return count
}

show(counter())
show(counter())
```

The current `remember` form captures one state variable; it is a deliberately
small stateful-function feature, not yet a general lexical-closure system.

### Bytecode execution parity

Optional local type annotations are runtime-checked in the AST runtime and, for
supported types, in the bytecode VM. Supported
built-in type names are `number`, `string`, `array`, `map`, `object`, `enum`, and
`function`; a declared enum name checks that specific enum. Initializers and
subsequent assignments are validated. Built-in and enum annotations are checked
by both the AST runtime and bytecode VM, including local variables inside functions.
Class-specific object annotations on local variables are still handled by the AST
runtime fallback. Function and method parameters may use the same annotations,
and a function may annotate its return type after `)`. Calls validate argument
values before the body runs; returned values are checked before the call completes.
Typed function signatures are enforced directly by the bytecode VM.

The bytecode compiler and VM also support first-assignment variable creation
and `repeat` loops. Bytecode repeat counts are checked at runtime for whole
numbers from 0 through 100000. The bytecode VM supports the single-state
`remember` callable form. Each remembered function owns an independent
captured value that persists across zero-argument calls. Captured values may
include numbers, strings, arrays, maps, or objects. This is intentionally
narrower than general lexical closures: it captures only the explicitly named
state variable, and does not capture arbitrary surrounding locals or accept
parameters. General nested function closures and upvalue capture remain future
work. The VM also supports
array and inclusive ascending/descending numeric `for-in` loops, plus nested
`break` and `continue` in `while`, `repeat`, and `for` loops. Bytecode array
mutation methods support `add`, `append`, and `remove` for array values.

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
- switch/case/default selection for numeric, string and enum values; first-match execution with no fall-through.
- enum declarations and typed enum members in the bytecode VM; enum values preserve enum/member identity through locals, arrays, function returns, printing, equality, and switch selection.
- `type_of(value)` reports `number`, `string`, `array`, `map`, `object`, `enum`, or `function`, consistently in the bytecode VM and AST runtime.
- break and continue, including nested loop handling and switch/loop control contexts.
- Arrays, indexing, mutation, push, pop and length.
- String-keyed maps with map, set, get, has_key and keys.
- Math, string and type-conversion built-ins.
- Interactive input(), file read/write/append, and try/catch error handling.
- Quoted-path module imports with nested import support and duplicate-load protection.
- Classes, objects, constructors, this, methods, inheritance, overriding and super.
- Public/private members, static members, interfaces and abstract classes.

The bytecode compiler also expands quoted-path imports before compilation. Nested imports and duplicate paths are handled, and missing modules fail compilation. Import paths are resolved from the process working directory. The regular CLI continues to use the AST runtime; bytecode imports do not yet imply bytecode is the default execution engine.

These capabilities are covered by individual shell regression tests in tests/. Implementation limits such as maximum collection sizes and recursion/import depths are safeguards, not permanent language-design guarantees.

## Switch statement semantics

The implemented selection statement uses this form:

~~~bal
switch expression {
    case value:
        statements
    default:
        statements
}
~~~

- The selector expression is evaluated once.
- Case expressions are checked in source order; only the first matching case body executes.
- `default` is optional and may appear at most once. It executes only when no case matches.
- Execution does not fall through from one case body to another.
- Numeric, string and enum values are supported by case matching.
- `break` exits the nearest switch or loop. A `continue` inside a switch nested in a loop continues that enclosing loop.
- If no case matches and there is no `default`, the switch completes without executing an arm.

The runnable example and focused regression coverage are `examples/switch.bal` and `tests/test_switch.sh`.

## Runtime memory management

The native runtime uses a tracked allocation arena for runtime-owned memory and performs conservative mark-and-sweep collection for managed arrays, maps and objects. Collection runs after completed top-level statements and at safe loop-iteration boundaries for while loops, numeric ranges and for-in loops. Roots include runtime variables, class static properties, the active return value, active for-in iterables, caller snapshots preserved across function calls, objects under construction, and selected in-flight statement values. Marking follows collection entries and object properties, preserving shared references and cycles. Unreachable managed containers and their owned backing buffers are reclaimed; the live-object limit is based on currently live objects rather than the total number ever constructed.

The collector defers a pass while nested expression evaluation is active, so values held only in C evaluation temporaries are not reclaimed. Reclamation then occurs at the next safe statement or loop boundary. Deep object graphs beyond the collector safety depth cause that pass to skip sweeping conservatively. Generic runtime allocations, module source buffers and parser-owned AST/token allocations retain their existing lifecycle. This is incremental reclamation for selected runtime-managed values, not a tracing collector for every allocation or a replacement for lexical-scope cleanup.

The sanitizer regression `tests/test_runtime_gc.sh` exercises long while/range/for-in loops, function and method calls, caller-variable restoration, object construction, aliasing, a self-referential map and bounded live allocations under AddressSanitizer and UndefinedBehaviorSanitizer.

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
- Add benchmarks before making performance claims. The initial numeric-loop comparison lives in `benchmarks/` and is a narrow baseline, not a general performance claim.
- Develop a separately tested bytecode VM prototype while retaining the AST runtime as the reference engine. See `docs/BYTECODE_VM_DESIGN.md`.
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

## Typed function signatures

BAL functions and class methods support optional parameter and return annotations:

```bal
function add(left: number, right: number): number {
    return left + right
}

function echo(value: string): string => value
```

The bytecode VM validates annotated arguments when functions and methods are called, and validates explicit return values. It also reports a runtime error if a function with a declared return type reaches its implicit end without returning a value. Supported annotations include built-in value types and specific enum names.

Named functions and methods support up to eight generic type parameters,
including their use inside nested collection annotations:

```bal
function identity<T>(value: T): T { return value }
function first<T>(items: array<T>): T { return items[0] }
function nested<T>(items: array<array<T>>): array<T> { return items[0] }
function choose<T, U>(first: T, second: U): U { return second }
function empty<T>(): array<T> { return [] }

show(identity<number>(42))
show(choose<string, number>("answer", 42))
let values = empty<number>()
```

The bytecode VM infers each generic type from supplied arguments on every call,
checks that repeated occurrences of each type variable resolve consistently,
and validates the return value against the inferred types. Inference descends
through array elements and map keys/values, including nested collections, and
applies inferred concrete annotations to non-empty collections. BAL maps use
string keys, so a generic map key type resolves to `string`. Empty collections
do not provide an element type to infer. This is runtime inference rather than
a compile-time static type system. Named generic function calls may supply
explicit type arguments in declaration order, which is useful when a function
has no arguments from which to infer a type (for example, `empty<number>()`).
Generic constraints and explicit generic arguments on method calls are not
implemented yet.

## Typed class fields

Instance and static class fields support the same runtime type annotations as typed variables. The bytecode VM checks a field's initial value during construction and every later property write. Inherited field metadata is resolved through the runtime class hierarchy, so assignments to inherited typed fields are checked as well. Supported field types include built-in value types and specific enum names.

## Typed arrays and maps

The bytecode VM supports `array<T>` and `map<string, T>` annotations on local
variables. Array declarations validate every initial element, and the VM enforces
the element type on indexed replacement and `add`/`append` operations. Map
declarations validate existing values, and `set()` validates every inserted or
replaced value. BAL maps use string keys, so `string` is the supported map key
type. Type metadata belongs to the collection storage, preserving checks through
shared references and aliases. The regression suite is `tests/test_typed_arrays_maps.sh`.

Nested collection annotations are supported recursively, including forms such as
`array<array<number>>`, `array<map<string, number>>`, and
`map<string, array<number>>`. Initialization checks descend through every nested
collection, and type metadata is propagated to nested collections so later array
appends/index writes and map `set()` calls remain checked even through aliases.

Collection annotations are valid in function and method signatures as well as
variable declarations. Parameters are checked before a call enters the function,
return values are checked before leaving it, and nested collection metadata is
propagated so mutation inside a passed or returned collection remains type-safe.
