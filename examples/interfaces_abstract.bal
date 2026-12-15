interface Drawable {
    function draw()
}

abstract class Shape {
    abstract function area()
}

class Circle extends Shape implements Drawable {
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
