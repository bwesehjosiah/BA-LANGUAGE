# BAL v1.8 constructors, this, and instance methods
class Person {
    let name = "Unknown"
    let age = 0

    function init(name, age) {
        this.name = name
        this.age = age
    }

    function introduce() {
        show(this.name)
        show(this.age)
    }
}

let first = Person("Josiah", 21)
let second = Person("Alice", 19)

first.introduce()
second.introduce()

first.name = "Boi Achiver"
first.introduce()
show(is_object(first))
show(is_object(second))
