# BAL numeric loop benchmark
# The workload stays within the interpreter's current 100,000-iteration safety cap.
let total = 0
let i = 0
while i < 100000 {
    total = total + i
    i = i + 1
}
show(total)
