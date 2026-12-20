# BA LANGUAGE (BAL) — OneCompiler integration kit

This directory is a contribution package for evaluating BAL as an additional OneCompiler language. It is **not** an official OneCompiler plugin and does not claim that OneCompiler currently supports BAL.

## Language identity

- Display name: BA LANGUAGE (BAL)
- Suggested language key: `bal`
- Source extension: `.bal`
- Interpreter executable: `bal`
- Source entry point: `compiler/main.c`
- Project: https://github.com/bwesehjosiah/BA-LANGUAGE

## Build on a Linux runner

The interpreter is implemented in C. The current single translation-unit entry point includes the lexer, parser, AST runtime and bytecode VM implementation files. The browser GUI renderer emits an HTML file; the native X11 backend is compiled only when `BAL_GUI_X11` is defined. For a headless hosted runner, leave that macro undefined.

Requirements: a C11 compiler (GCC or Clang) and the math library.

```sh
cc -std=c11 -O2 -Wall -Wextra compiler/main.c -lm -o bal
./bal integrations/onecompiler/examples/hello.bal
```

For a container build, see `Dockerfile`. No X11 development package is needed for the headless build. Do not enable `BAL_GUI_X11` in a headless execution container.

## Run contract

The current CLI accepts one source file path:

```sh
./bal /workspace/main.bal
```

It reads user input from standard input for BAL `input()` calls, writes program output to standard output, diagnostics to standard error, and returns a non-zero exit status on parse/runtime failure. `--check` parses/checks a source file without executing it:

```sh
./bal --check /workspace/main.bal
```

A OneCompiler adapter should write the submitted source to a per-run `main.bal`, invoke `bal main.bal` in an isolated working directory, forward stdin, capture stdout/stderr and preserve the process exit code. Apply OneCompiler's own CPU, memory, time, filesystem and network restrictions. Do not share a writable working directory between executions.

## Current integration limitations

- BAL is not yet registered in OneCompiler's language selector or execution service.
- This package provides a native C interpreter build/run contract, not a OneCompiler-specific API adapter. The platform team must map it to their internal runner interface.
- The current browser GUI backend generates a static HTML preview. Browser button clicks do not execute BAL callbacks; do not advertise browser GUI callbacks as working.
- Native X11 GUI requires a display server and is intentionally excluded from the headless runner build.
- The interpreter is still evolving. The project README and tests describe the current language surface; unsupported VM constructs may fall back to the AST runtime.

## Smoke test

From the repository root:

```sh
sh integrations/onecompiler/tests/smoke.sh
```

This compiles a fresh temporary interpreter and checks basic output, function execution, and syntax-check mode.

## Suggested OneCompiler integration checklist

1. Confirm the platform's supported runtime packaging and compiler image requirements.
2. Add `.bal` source-file recognition and a `bal` language key.
3. Build the interpreter in the platform's controlled build image, or use a reviewed pinned release artifact.
4. Run each submission in a fresh isolated sandbox with strict resource limits.
5. Forward standard input and capture standard output, standard error and exit status.
6. Add syntax highlighting/editor mode separately from runtime support.
7. Add regression tests using the smoke examples and the upstream test suite.

Please coordinate any production integration changes with the BA LANGUAGE maintainer before publishing a versioned runner.
