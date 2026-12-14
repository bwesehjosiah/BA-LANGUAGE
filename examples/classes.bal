# BAL v1.7 per-instance properties
class Person {
    let name = "Josiah"
    let age = 20
    let active = 1
}

let first = Person()
let second = Person()

show(first.name)
show(first.age)
show(first.active)

first.name = "Boi Achiver"
first.age = 21
second.name = "Alice"

show(first.name)
show(first.age)
show(second.name)
show(second.age)
show(is_object(first))
show(is_object(second))
