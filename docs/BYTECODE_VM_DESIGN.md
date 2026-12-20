# BAL Bytecode Virtual Machine — Design Draft

**Status:** verified bytecode VM is the default execution engine for scripts it can compile; unsupported scripts fall back to the AST runtime. The interactive REPL remains AST-backed.

## Goals

1. Preserve existing BAL semantics while introducing a measurable execution engine.
2. Keep bytecode independent of parser node memory and source-buffer lifetime.
3. Validate instruction operands, control-flow regions and stack effects before execution.
4. Add instructions incrementally with tests and differential checks against the AST runtime.
5. Keep the AST interpreter as the fallback until feature parity is demonstrated.

## Implemented numeric VM

`compiler/bytecode.h` and `compiler/bytecode.c` provide numeric and bounded string constants, tagged number/string/array locals, local loads/stores, numeric arithmetic, string concatenation, equality and ordering comparisons, conditional/unconditional jumps, calls and returns. The verifier checks instruction/constant/local bounds, function metadata, non-overlapping contiguous code regions, jump targets constrained to their owning region, stack effects, call arity metadata and reachable returns.

The VM uses bounded operand-stack storage, bounded call frames, bounded locals and a hard instruction-step budget. Each function invocation receives an isolated local frame. Arguments are copied into parameter slots in source order; a return restores the caller's stack and pushes the returned tagged value. Recursion is supported within the frame and instruction limits.

## AST-to-bytecode compiler

The restricted compiler supports numeric, string and array literals, array indexing, indexed assignment, switch statements, and the `length(array)` and map built-ins `map()`, `set()`, `get()`, `has_key()` and `keys()`, local variables, assignments, `show`, numeric expressions, string concatenation, comparisons, `if`/`else`, `while`, positional functions, nested calls, recursion and `return`. Function declarations are collected before code generation, allowing forward calls and recursion. Each function has independent metadata for its code range, arity and local count.

Examples covered by tests include a square function, a two-argument function and recursive factorial. Unknown functions and wrong argument counts are rejected at compile time. Functions that fall through return numeric zero. `show` emits VM console output in both main programs and supported functions. `switch`/`case`/`default` are compiled to equality tests and bounded jumps; the selector is evaluated once, case expressions are evaluated in order until a match, and `break` exits the switch. `continue` inside a switch nested in a loop targets the nearest enclosing loop.

Locals are assigned bounded slots. The compiler currently uses a flat local table: lexical shadowing and block-local lifetime are not implemented. Unsupported AST nodes and unsupported value operations are rejected. String literals are decoded into VM-owned fixed-capacity storage (255 payload bytes per string); concatenation is bounded and does not allocate heap memory. Arrays use VM-owned fixed-capacity pools (64 arrays, 64 elements per array), with handles stored in values; nested arrays and indexed mutation are supported. Maps use 32 VM-owned handles with up to 64 entries each; keys are bounded strings and values may contain numbers, strings, arrays, maps or objects. `keys(map)` returns a bounded array of key strings. Map mutation is shared by copied handles. Basic property objects use 32 VM-owned handles with up to 64 properties each and support `object()`, `set_property(object, name, value)`, `get_property(object, name)` and `has_property(object, name)`. The compiler also supports dot-property reads and writes (`user.age`, `user.age = 22`) on these object handles. A restricted class subset supports `class User { let age = 21 }`, `User()` construction, number/string literal field defaults, and independent instances. Instance `init(...)` constructors can receive arguments and initialize fields through `this`; instance methods can receive arguments, read/write `this` properties, and return values. Calls such as `user.add(3)` are compiled to bounded VM function calls. Single inheritance is supported when the parent is declared before the child: parent fields initialize before child fields, parent methods are available on child instances, overridden methods are selected using the object’s runtime class, calls made through inherited methods dispatch to the child override, and `super.method(...)` remains statically bound to the nearest parent implementation. A child without its own `init` inherits the nearest parent constructor; a child constructor can explicitly call `super.init(...)`. Class instances reuse the bounded object pool. This remains restricted class support: method overriding is limited to methods in a direct inheritance chain and class identity is stored in bounded VM objects; unrelated classes cannot declare the same ordinary method name. Static method calls (`ClassName.method(...)`) are supported, including inherited static methods; static methods receive ordinary parameters without an implicit `this`, and cannot be invoked through an instance. Public static number/string literal fields support class-qualified reads and writes (`Counter.total`, `Counter.total = 3`) and are isolated per class. Static storage currently uses the bounded object pool (at most 32 declared classes, sharing the pool with instances); inherited static fields resolve to and share the declaring parent class storage; a child declaration with the same name creates independent child storage. Public/private/protected visibility is enforced for instance and static fields and methods at runtime. Private members are accessible only from methods declared by their owning class; protected members are accessible from methods declared by the owning class or one of its subclasses, but not from external code or unrelated classes. Protected access follows the declaring member owner through the class ancestry chain. Constructor overloads are selected by argument count, duplicate constructor signatures are rejected, and a child without its own constructors inherits its parent constructor overloads. Non-literal field initializers are not implemented. Compile-time interface conformance is supported for declared `interface` method signatures: classes may use `implements`, every required method must exist on the class or an ancestor, and its parameter count must match. Interface declarations do not create runtime objects or dispatch tables. Array indices must be non-negative integral numbers within bounds. `length(array)` and `length(map)` return the number of elements or entries. Function parameters, locals and return values preserve their value type. This is not a complete BAL runtime.

## Not implemented

Full BAL class semantics, enum values, lexical shadowing, general closures/upvalues, dynamically sized garbage-collected VM values, most built-ins and full standard-library integration are not supported. Module imports and try/catch are implemented in the documented restricted forms. The `remember` feature supports only its documented single captured state variable and is not a general closure implementation. The bytecode compiler performs compile-time interface conformance checks for the documented method-signature subset. The VM currently implements only the documented restricted class subset. The normal CLI tries verified bytecode first and falls back to the AST runtime when compilation rejects a feature. If VM execution fails before any output, the CLI retries with the AST runtime; after output has occurred, it reports the VM error rather than replaying the program and risking duplicated side effects. The REPL remains AST-backed.

## Safety requirements

- Reject malformed bytecode before executing it.
- Check constant indices, local indices, function metadata, call targets, arity and jump targets.
- Constrain branches to their owning main/function region.
- Detect stack overflow/underflow, call-frame exhaustion and runaway execution.
- Keep runtime allocations under existing ownership rules until a separately reviewed VM value model exists.
- Never execute unverified bytecode loaded from external files.

## Milestones

1. **Numeric prototype:** instruction representation, arithmetic execution and tests. (Implemented.)
2. **Verifier:** instruction validation and stack-effect analysis. (Implemented for current opcodes.)
3. **AST compiler:** numeric expressions, locals, assignments and `show`. (Restricted subset implemented.)
4. **Control flow:** numeric comparisons, `if`/`else`, and `while`. (Restricted subset implemented.)
5. **Functions:** calls, frames, returns and recursion. (Bounded positional functions implemented.)
6. **Value model:** numbers, bounded strings, arrays, maps and object references implemented.
7. **Parity gate:** run conformance tests against both engines for the supported subset. (Incremental coverage; full parity remains outstanding.)
8. **CLI integration:** compile supported scripts to bytecode by default, retain AST fallback, and keep the persistent REPL on the AST runtime. (Implemented; feature parity and performance work continue.)

## Exception handling

The bytecode compiler lowers `try { ... } catch error_name { ... }` into handler registration and cleanup instructions. Runtime errors unwind to the nearest active handler, restore its operand-stack and call-frame state, and bind the error message as a string in the catch variable. Nested handlers and errors propagated from called functions are supported. A catch handler is scoped to the active VM execution; uncaught errors still fail execution.
