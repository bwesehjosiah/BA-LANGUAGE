# BA LANGUAGE function demonstration
# Functions can be declared before or after their use.

function square(number) {
    return number * number
}

function add(left, right) {
    let total = left + right
    return total
}

let result = add(square(4), 3)
show(result)

let another = square(5) + add(2, 3)
show(another)
