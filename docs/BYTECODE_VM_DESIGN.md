# BAL Bytecode Virtual Machine — Design Draft

**Status:** prototype foundation, not yet the default execution engine.

## Goals

1. Preserve the existing BAL language semantics while introducing a measurable
   execution engine beneath the AST runtime.
2. Keep bytecode independent of parser node memory and source-buffer lifetime.
3. Use explicit, validated instruction operands and bounded stack operations.
4. Add instructions incrementally, with unit tests and differential tests against
   the AST interpreter.
5. Do not switch normal BAL execution to the VM until feature parity is proven.

## Initial prototype

`compiler/bytecode.h` and `compiler/bytecode.c` define a small numeric stack
machine. The current instruction set supports constants, local-variable loads and stores,
addition, subtraction, multiplication, division, unary negation, numeric comparisons,
local loads/stores, conditional/unconditional jumps and return. A verifier checks instruction
and constant bounds, stack effects, return shape and unreachable instructions
before execution. The VM has bounded instruction, constant, local-slot and operand-stack
storage, and reports invalid constant indices, stack underflow, division by zero,
missing return and malformed instruction streams.

This prototype is intentionally not a complete BAL VM. It does not yet execute functions, strings, arrays, maps, objects, modules,
exceptions or garbage-collected values.

## AST-to-bytecode expression compiler

`compiler/bytecode_compiler.c` compiles numeric AST expressions and a restricted
whole-program subset into verified stack bytecode. The program subset supports
`let` declarations, assignments to previously declared local variables, numeric
expressions, `show`, numeric comparisons, `if`/`else`, and `while` loops. The VM returns the value of the last `show`; it does not
yet reproduce BAL console output or formatting. Locals are assigned bounded VM
slots, and the compiler rejects duplicate declarations, unknown variables,
unsupported statements, strings, comparisons and unsupported expressions.
`tests/test_bytecode_compiler.sh` exercises source-to-VM arithmetic, variable
loads/stores, reassignment, comparison, conditional branches, loops, and rejection
cases. The VM enforces a hard instruction-step budget to prevent runaway loops.

## Planned instruction families

- Values: constants, nil, booleans, strings, pop, duplicate.
- Locals and globals: load/store local (initial local-slot support is implemented), load/store global.
- Arithmetic and comparison: numeric operators, equality and ordering.
- Control flow: unconditional and conditional jumps (implemented), loop back-edge (implemented).
- Calls: call, return, closure creation and upvalue access.
- Collections: array/map creation, indexing and mutation.
- Objects: property access, method calls and construction.
- Runtime integration: built-ins, imports, exceptions and source locations.

Instruction operands must use explicit widths and validation. Branch targets must
be checked before execution. The VM must define stack effects for every opcode.

## Compiler pipeline

The intended pipeline is:

`source -> lexer -> parser -> AST -> bytecode compiler -> verifier -> VM`

The AST interpreter remains available as a reference engine. During development,
the same supported source programs will run through both engines and their
observable outputs and errors will be compared.

## Safety requirements

- Reject malformed bytecode before executing it.
- Check constant indices, local indices, jump targets and stack depth.
- Detect stack overflow and underflow.
- Define division-by-zero and numeric overflow behavior.
- Keep runtime allocations under the existing ownership/GC rules until a
  separately reviewed VM value model is ready.
- Never execute unverified bytecode loaded from external files.

## Milestones

1. **Numeric prototype:** instruction representation, arithmetic execution and
   unit tests. (Started.)
2. **Verifier:** instruction validation and stack-effect analysis.
3. **AST compiler:** numeric expressions, local variables, assignments and `show`
   result capture. (Initial restricted subset implemented.)
4. **Control flow:** numeric comparisons, `if`/`else`, and `while` loops. (Initial
   restricted subset implemented.)
5. **Functions:** calls, frames, returns and recursion.
6. **Value model:** strings, collections and object references.
7. **Parity gate:** run the full conformance suite against both engines for the
   supported subset.
8. **Opt-in VM:** add an explicit CLI switch; keep AST execution as default.
9. **Default decision:** only after correctness, sanitizer and benchmark evidence.
