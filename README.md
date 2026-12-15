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

The AST runtime currently executes numeric expressions and comparisons, string literals and values, variables, assignments, branches, loops, function calls, and returns. The interactive prompt now uses the same lexer, parser, and AST runtime as source files. REPL variables persist between submissions, and multiline function and control-flow blocks are accepted. Quoted file imports are implemented experimentally with `import "path/to/module.bal"`. Imported functions are available in the same runtime.

## Modules

Reusable functions can live in a separate `.bal` file:

```bal
# modules/math.bal
function square(value) {
    return value * value
}
```

Import that file from another BAL program:

```bal
import "modules/math.bal"
show(square(9))
```

The current loader supports nested imports, duplicate-load protection, and module files up to 1 MB. Paths are resolved from the process working directory. Namespaces, selective imports/exports, and package management are not implemented yet.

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

## Dictionaries and maps

BAL v1.5 introduces mutable string-keyed maps through built-in operations:

```bal
let user = map()
set(user, "name", "Josiah")
set(user, "age", 20)
show(get(user, "name"))
show(has_key(user, "age"))
show(keys(user))
show(length(user))
```

- `map()` creates an empty map.
- `set(map, key, value)` inserts or updates a value.
- `get(map, key)` retrieves a value and reports an error for a missing key.
- `has_key(map, key)` returns 1 when a key exists, otherwise 0.
- `keys(map)` returns the keys as an array.
- `length(map)` returns the number of entries.

Keys are strings, and each map currently supports up to 256 entries.


## Object-oriented programming (v1.6 foundation)

The lexer and parser recognize `class` declarations containing field declarations and method declarations. Objects receive independent copies of their declared field defaults, and properties can be read or updated with dot notation:

```bal
class Person {
    let name = "Josiah"
    let age = 20

    function greet() {
        show("Hello from a BAL class method!")
    }
}
```

The runtime registers class definitions before executing a program and rejects duplicate class names. Native objects can now be created with `Person()`. Each instance receives a distinct identity, and `is_object(value)` checks whether a value is an object. BAL v1.8 adds `init(...)` constructors, the `this` reference, and instance method calls such as `person.introduce()`. Constructor arguments are checked against the `init` parameter list. Each object currently supports up to 128 properties.


## Advanced object-oriented programming (v2.0 — in progress)

A class can extend a previously declared class. Child objects receive inherited fields, and child classes can call inherited methods or override them:

```bal
class Animal {
    let name = "Unknown"

    function speak() {
        show("Animal speaks")
    }
}

class Dog extends Animal {
    function bark() {
        show("Woof!")
    }
}

let dog = Dog()
dog.name = "Buddy"
dog.speak()
dog.bark()
```

Parent classes must be declared before child classes. Child fields are initialized after inherited fields. A child method with the same name overrides the inherited method. If a child does not define `init(...)`, it inherits the parent's constructor. `super.method(...)` explicitly calls the parent implementation, and `super.init(...)` can invoke a parent constructor. Multi-level inheritance is supported. Multiple inheritance, access modifiers (`private`/`public`), and static methods are not implemented yet.

Run the inheritance example and regression test with:

```sh
./bal examples/inheritance.bal
sh tests/test_inheritance.sh
```


### Calling parent implementations with `super`

Use `super.method(...)` inside an instance method to call the next implementation in the parent chain. This also works for constructors:

```bal
class Base {
    let name = "Unknown"
    function init(name) {
        this.name = name
    }
    function speak() {
        show("Base speaks")
    }
}

class Child extends Base {
    function init(name) {
        super.init(name)
    }
    function speak() {
        super.speak()
        show("Child speaks")
    }
}

let item = Child("Buddy")
item.speak()
show(item.name)
```

Run the advanced OOP example and tests:

```sh
./bal examples/advanced_oop.bal
sh tests/test_inheritance.sh
```


## Access modifiers (v2.0)

Class fields and methods are public by default. Use `private` to restrict a member to methods declared in the same class. A private member cannot be read, written, or called from outside its declaring class:

```bal
class BankAccount {
    private let balance = 0

    private function adjust(amount) {
        this.balance = this.balance + amount
    }

    public function deposit(amount) {
        this.adjust(amount)
    }

    public function get_balance() {
        return this.balance
    }
}

let account = BankAccount()
account.deposit(50)
show(account.get_balance())
```

The runtime checks private property reads/writes and private method calls. `public` explicitly documents the default visibility. Static members are a separate planned feature and are not included in this stage.


## Static methods and properties (v2.1)

Use `static` to declare class-level properties and methods. Access them through the class name without constructing an object:

```bal
class Calculator {
    static let version = "1.0"

    static function add(a, b) {
        return a + b
    }
}

show(Calculator.version)
show(Calculator.add(10, 20))
```

Static properties can be updated through the class name. Static methods do not receive `this`; instance methods and static methods are called through their respective object or class. Static members also support `private` visibility.


## Interfaces and abstract classes (v2.2)

Interfaces declare required method names and parameter counts. A class uses `implements` to promise those methods; the runtime validates the contract before executing the program. Multiple interfaces can be listed with commas.

```bal
interface Drawable {
    function draw()
}

class Icon implements Drawable {
    function draw() {
        show("Drawing icon")
    }
}
```

Abstract classes cannot be instantiated. They can declare abstract methods without bodies; concrete subclasses must implement every inherited abstract method.

```bal
abstract class Shape {
    abstract function area()
}

class Square extends Shape {
    function area() {
        return 25
    }
}
```

Run the example and regression test:

```sh
./bal examples/interfaces_abstract.bal
sh tests/test_interfaces.sh
```
