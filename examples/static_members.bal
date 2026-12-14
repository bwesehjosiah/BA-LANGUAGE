# BAL v2.1: class-level static members
class Calculator {
    static let version = "1.0"
    static let last_result = 0

    static function add(a, b) {
        return a + b
    }

    static function remember(value) {
        Calculator.last_result = value
    }

    static function get_last_result() {
        return Calculator.last_result
    }
}

show(Calculator.version)
show(Calculator.add(10, 20))
Calculator.remember(30)
show(Calculator.get_last_result())
