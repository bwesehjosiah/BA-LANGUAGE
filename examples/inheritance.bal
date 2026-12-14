# BAL v1.9 class inheritance
class Animal {
    let name = "Unknown"

    function speak() {
        show("Animal speaks")
    }
}

class Dog extends Animal {
    let breed = "Mixed"

    function bark() {
        show("Woof!")
    }
}

let dog = Dog()
dog.name = "Buddy"
dog.speak()
dog.bark()
show(dog.name)
show(dog.breed)
show(is_object(dog))
