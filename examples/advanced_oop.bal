# BAL v2.0: super and multilevel inheritance
class Base {
    let name = "Unknown"

    function init(name) {
        this.name = name
    }

    function introduce() {
        show("Hello from Base")
    }
}

class Middle extends Base {
    function init(name) {
        super.init(name)
    }

    function introduce() {
        super.introduce()
        show("Hello from Middle")
    }
}

class Developer extends Middle {
    function code() {
        show(this.name)
        show("Imagine. Code. Build. Achieve.")
    }
}

let person = Developer("Boi Achiver")
person.introduce()
person.code()
