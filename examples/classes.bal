# BAL v1.6 class declarations and native object instantiation
class Person {
    let name = "Josiah"
    let age = 20

    function greet() {
        show("Hello from a BAL class method!")
    }
}

show("BAL class declaration parsed successfully!")
let first = Person()
let second = Person()
show(first)
show(second)
show(is_object(first))
show(is_object(second))
