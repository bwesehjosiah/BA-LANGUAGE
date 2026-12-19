let score = 85
switch score {
    case 100:
        show("Perfect")
    case 85:
        show("Excellent")
    case 50:
        show("Average")
    default:
        show("Keep trying")
}
let direction = "north"
switch direction {
    case "north":
        show("Moving north")
    case "south":
        show("Moving south")
    default:
        show("Unknown direction")
}
enum Direction {
 NORTH
 SOUTH
 EAST
}
let heading = Direction.NORTH
switch heading {
    case Direction.NORTH:
        show("North selected")
    case Direction.SOUTH:
        show("South selected")
    default:
        show("Other direction")
}
let i = 0
while i < 3 {
    i = i + 1
    switch i {
        case 2:
            show("switch break")
            break
        default:
            show(i)
    }
}
for x in 1..4 {
    switch x {
        case 2:
            show("loop break")
            break
        default:
            show(x)
    }
}
let count = 0
while count < 5 {
    count = count + 1
    switch count {
        case 2:
            continue
        default:
            show(count)
    }
}
