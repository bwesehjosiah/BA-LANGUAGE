# BA LANGUAGE (BAL)

**BA LANGUAGE** is an independent, general-purpose programming language created by **Boi Achiver**.

> Imagine. Code. Build. Achieve.

BAL has its own lexer, recursive-descent parser, AST runtime, .bal source format and growing standard library. The implementation is written in C; BAL programs are written in BAL.

The normal CLI now compiles supported `.bal` scripts to verified bytecode and executes them on the BAL virtual machine. Scripts that use features outside the VM's supported subset automatically use the AST runtime instead. The interactive REPL remains on the AST runtime to preserve its persistent session behavior. The VM includes functions, loops, arrays, maps, classes, imports and nested `try`/`catch` for its supported subset; it is not yet a complete replacement for every AST runtime feature. See [the VM design](docs/BYTECODE_VM_DESIGN.md) and [the benchmark guide](benchmarks/README.md).

## Visual Studio Code

BAL includes a VS Code extension for `.bal` files, syntax highlighting, snippets, autocomplete, compiler-backed live diagnostics, and workspace build/run tasks. Install the packaged extension at `editors/vscode/ba-language/ba-language-support-0.3.0.vsix`, open this repository as the workspace, and press `Ctrl+Shift+B` to build and run the active BAL file. Android users can use code-server in Termux; see [the VS Code setup guide](editors/vscode/README.md).

## Install and run

### Android (Termux)

Install BAL on a fresh Termux setup with one command (no source clone or compiler needed):

~~~sh
curl -fsSL https://raw.githubusercontent.com/bwesehjosiah/BA-LANGUAGE/main/scripts/install-termux.sh | bash
~~~

The installer adds the BA LANGUAGE package source and installs the `bal` command. On later installs or updates, use the normal Termux package manager:

~~~sh
pkg install bal
pkg upgrade
~~~

Run a BAL program from any folder:

~~~sh
bal hello.bal
~~~

The package repository currently targets 64-bit ARM Android (Termux `aarch64`).

### Windows, Linux and macOS

Download the archive for your operating system from [GitHub Releases](https://github.com/bwesehjosiah/BA-LANGUAGE/releases), extract the `bal` executable (`bal.exe` on Windows), and run it from a terminal. Add its folder to `PATH` to use `bal` from any project directory. Release archives include SHA-256 checksums.

### Build from source

Requirements: Clang or GCC.

~~~sh
clang -std=c11 -O2 -Wall -Wextra compiler/main.c -o bal
./bal examples/hello_install.bal
~~~

The release workflow builds desktop binaries when a `v*` tag is pushed. The Termux package workflow builds an Android `aarch64` package and publishes it to the BA LANGUAGE APT repository when compiler/package files change.

## Language overview

### Typed variables

BAL supports optional runtime-checked annotations on local variables:

```bal
let age: number = 21
let name: string = "Josiah"
enum Direction {
    NORTH
    SOUTH
}
let heading: Direction = Direction.NORTH
```

Built-in annotation names are `number`, `string`, `array`, `map`, `object`,
`enum`, and `function`. A declared enum name (such as `Direction`) checks the
specific enum type. Initial values and later assignments are checked in both
the AST runtime and bytecode VM for supported types. The bytecode VM also checks
typed function parameters and returns, typed class fields, and collection element
or value types. Class-specific object annotations on local variables still use the
AST runtime fallback.
Functions and methods can also annotate parameters and return values:

```bal
function add(left: number, right: number): number {
    return left + right
}

function echo(value: string): string => value
```

BAL validates arguments at each call and validates returned values. Typed
function signatures currently use the AST runtime fallback; the bytecode VM
will not silently execute them without those checks.

### Variables, expressions and control flow

~~~bal
let price = 150
let quantity = 3
let total = price * quantity

if total > 300 {
    show("Large order")
} else {
    show("Small order")
}

let count = 0
while count < 3 {
    show(count)
    count = count + 1
}
~~~

BAL supports numeric and string values, arithmetic and comparison expressions, reassignment, arrays, mutable arrays, string-keyed maps, if/else, while, for-in, inclusive numeric ranges, switch/case/default, break and continue.

### Switch statements

~~~bal
let score = 85
switch score {
    case 100:
        show("Perfect")
    case 85:
        show("Excellent")
    default:
        show("Keep trying")
}
~~~

A switch evaluates its selector once and runs the body of the first matching `case`. The optional `default` body runs when no case matches. A switch may contain at most one `default`; cases do not fall through. `break` exits the nearest switch or loop. `continue` targets an enclosing loop, including when it appears inside a switch nested in that loop. Switch cases support numeric, string and enum values. Enum values keep their type identity in the bytecode VM, print as `EnumName.MEMBER`, and compare by both enum name and member; they are distinct from ordinary strings. `type_of(value)` returns `number`, `string`, `array`, `map`, `object`, `enum`, or `function` for supported runtime values.

### Functions

~~~bal
function square(value) {
    return value * value
}

function add(left, right) {
    return left + right
}

show(add(square(4), 3))
~~~

Functions support parameters, return values, nested calls and local variable restoration.

### Arrays and maps

~~~bal
let scores: array<number> = [10, 20, 30]
scores[1] = 25
scores.add(40)

let names: array<string> = ["Josiah", "Andy"]

let scores_by_name: map<string, number> = map()
set(scores_by_name, "Josiah", 95)
show(pop(scores))
show(length(scores))

let user = map()
set(user, "name", "Boi Achiver")
set(user, "level", 2)
show(get(user, "name"))
show(keys(user))
~~~

Typed arrays validate every initial element, indexed replacement, and appended value.
Nested annotations such as `array<array<number>>` and
`map<string, array<number>>` are checked recursively, including later mutations
inside nested collections. Collection annotations are also supported in function
and method parameters and return types, including nested collection signatures. Typed maps validate their initial entries and every value inserted with `set()`;
map keys remain strings, so the supported key annotation is `string`. Collection
type metadata is attached to the shared collection, so aliases keep the same checks.
Current implementation safeguards include up to 256 map entries.

### Standard library

- Math: sqrt, pow, abs, round, floor, ceil, min, max.
- Conversion: to_number, to_string.
- Strings: upper, lower, trim, contains, replace, split, join.
- Input and files: input, file_exists, read_file, write_file, append_file.
- Collections and helpers: length, push, pop, map, set, get, has_key, keys, is_object.

### Student Management example

Run `bal examples/student_management.bal` to use the console student manager. It supports adding, listing, searching, updating and soft-deleting records. Records persist in `students.db` in the current working directory, so run the program from a directory where you want that data file stored. The current `read_file()` runtime limit means this example database is limited to 500 characters. The `|` and `~` characters are reserved as storage separators in student fields.

### BA Student Manager 2.0

The dual-interface student manager example is `examples/student_manager_2.bal`. It uses SQLite for persistent student records and provides add, list, search, update and delete callbacks in native desktop mode. It can also generate a browser HTML preview. See [the Student Manager 2.0 guide](docs/STUDENT_MANAGER_2.md) for Android/X11 setup and the current browser-preview limitation.

### Error handling and modules

~~~bal
try {
    let value = to_number("not a number")
} catch problem {
    show(problem)
}

import "modules/math.bal"
show(square(9))
~~~

Imports use quoted file paths, support nested imports and skip modules already loaded in the current runtime. Paths are currently resolved relative to the process working directory. Namespaces, selective imports/exports and package management are not implemented.

### Object-oriented programming

BAL supports classes, independent object instances, fields, init constructors, this, instance methods, single inheritance, overriding, super, multi-level inheritance, public/private members, static properties and methods, interfaces, and abstract classes.

~~~bal
interface Drawable {
    function draw()
}

abstract class Shape {
    abstract function area()
}

class Circle extends Shape implements Drawable {
    let radius = 5

    function draw() {
        show("Drawing circle")
    }

    function area() {
        return 25
    }
}

let circle = Circle()
circle.draw()
show(circle.area())
~~~

Interfaces currently validate required method names and parameter counts. Concrete classes must implement inherited abstract methods. Multiple inheritance is not supported.

## Examples

The examples/ directory contains runnable BAL programs:

~~~sh
./bal examples/interfaces_abstract.bal
./bal examples/advanced_oop.bal
./bal examples/mutable_arrays.bal
./bal examples/switch.bal
~~~

## Runtime memory management

BAL performs conservative mark-and-sweep reclamation for managed arrays, maps and objects. It collects after completed top-level statements and at safe loop-iteration boundaries, including while loops, numeric ranges and for-in loops. Values reachable from runtime variables, class static properties, the active return value, active loop iterables and explicit temporary roots are retained. Shared references and cycles are supported, and replaced or otherwise unreachable managed containers and objects can be reclaimed during a runtime session.

The collector defers a pass while nested expression evaluation is active, preventing it from reclaiming values held only in C evaluation temporaries. In those cases reclamation occurs at the next safe statement or loop boundary. Deep object graphs beyond the collector safety depth are retained conservatively. Generic runtime allocations, module source buffers and parser-owned AST/token memory continue to use their existing cleanup paths. This is incremental automatic reclamation, not a tracing collector for every runtime allocation.

## Test suite

Run every regression script from the repository root:

~~~sh
for test in tests/test_*.sh; do
    sh "$test" || exit 1
done
~~~

GitHub Actions runs regression tests on pushes and pull requests to main. Local and CI results are separate checks; consult Actions for the status of a particular commit.

## Current limitations

BAL is actively evolving and is not yet a stable 1.0 language specification. Some runtime structures still have fixed implementation limits. The language does not yet provide a complete static type system, logical operators, closures, package manager, formatter, linter, debugger or language server. Error messages and source-location reporting also need continued improvement. Treat undocumented behavior as subject to change.

## Design and roadmap

See docs/LANGUAGE_DESIGN.md for design principles, implemented capabilities, known gaps and the engineering roadmap. New features should include examples, regression tests and documentation before being treated as stable.

### Typed function signatures

BAL supports runtime-checked parameter and return annotations for functions and methods:

```bal
function add(left: number, right: number): number {
    return left + right
}

function echo(value: string): string => value
```

The bytecode VM enforces argument types, return types, and missing returns.

Named functions and methods accept up to eight generic type parameters. The VM
infers each concrete runtime type from arguments, enforces consistency across
repeated uses of each parameter, checks the return value against the inferred
types, and propagates inferred element types into non-empty typed arrays. This
is runtime inference, not compile-time static typing.

```bal
function identity<T>(value: T): T { return value }
function first<T>(items: array<T>): T { return items[0] }
function wrap<T>(value: T): array<T> { return [value] }
function choose<T, U>(first: T, second: U): U { return second }

show(identity("BAL"))
show(first([10, 20, 30]))
show(wrap("Josiah"))
show(choose("answer", 42))
```

### Typed class fields

Class fields can declare runtime-checked types. The bytecode VM checks field defaults during object construction and validates every later assignment, including inherited and static fields:

```bal
class Account {
    let balance: number = 0
    static let currency: string = "NGN"
}

let account = Account()
account.balance = 250
Account.currency = "NGN"
```
