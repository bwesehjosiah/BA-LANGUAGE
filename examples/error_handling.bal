show("BAL Error Handling")
try {
    let amount = to_number("not-a-number")
    show(amount)
} catch problem {
    show(problem)
}
try {
    let content = read_file("missing-bal-file.txt")
    show(content)
} catch problem {
    show("File error caught")
    show(problem)
}
show("Execution continues after caught errors")
