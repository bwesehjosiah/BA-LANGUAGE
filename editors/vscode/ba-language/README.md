# BA LANGUAGE Support 0.3.0

A Visual Studio Code extension for `.bal` files. Features include:

- BAL syntax highlighting, comments, bracket support and snippets.
- Autocomplete for BAL keywords, built-ins, and declarations found in the current file (`let`, functions, classes, enums, interfaces, loop variables and catch variables).
- Compiler-backed live lexer/parser diagnostics using `bal --check`; the check parses source without executing the program.
- Lightweight fallback delimiter/string checks when the workspace compiler has not been built.
- Command Palette action: **BAL: Restart Language Server**.

Compiler diagnostics report lexical and parser errors. Runtime errors, semantic type checking, go-to-definition, debugging and refactoring are not implemented yet. Build the BAL compiler in the workspace before opening files to enable compiler-backed diagnostics.
