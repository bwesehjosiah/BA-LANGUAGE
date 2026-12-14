show("Range break")
for i in 1..10 {
    if i == 5 {
        break
    }
    show(i)
}

show("Range continue")
for i in 1..5 {
    if i == 3 {
        continue
    }
    show(i)
}

show("Array continue")
let values = [10, 20, 30, 40]
for value in values {
    if value == 20 {
        continue
    }
    show(value)
}

show("While break")
let count = 1
while count <= 5 {
    if count == 4 {
        break
    }
    show(count)
    count = count + 1
}

show("Nested loops")
for outer in 1..2 {
    for inner in 1..3 {
        if inner == 2 {
            break
        }
        show(outer * 10 + inner)
    }
}

show("Break and continue completed!")
