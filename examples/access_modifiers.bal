# BAL v2.0: public and private class members
class BankAccount {
    private let balance = 0

    private function update_balance(amount) {
        this.balance = this.balance + amount
    }

    public function deposit(amount) {
        this.update_balance(amount)
    }

    public function get_balance() {
        return this.balance
    }
}

let account = BankAccount()
account.deposit(1500)
show(account.get_balance())
