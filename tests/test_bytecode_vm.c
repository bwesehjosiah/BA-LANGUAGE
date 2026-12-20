#include "../compiler/bytecode.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition, message) do { \
    if (!(condition)) { fprintf(stderr, "FAIL: %s\\n", message); return 1; } \
} while (0)

static int test_arithmetic(void) {
    BalBytecode program;
    BalVmResult result;
    bal_bytecode_init(&program);

    int a = bal_bytecode_add_constant(&program, 8.0);
    int b = bal_bytecode_add_constant(&program, 3.0);
    int c = bal_bytecode_add_constant(&program, 2.0);
    CHECK(a >= 0 && b >= 0 && c >= 0, "add constants");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, a), "emit a");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, b), "emit b");
    CHECK(bal_bytecode_emit(&program, BAL_BC_SUBTRACT, 0), "emit subtract");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, c), "emit c");
    CHECK(bal_bytecode_emit(&program, BAL_BC_MULTIPLY, 0), "emit multiply");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit return");
    char verification_error[128];
    CHECK(bal_bytecode_verify(&program, verification_error, sizeof(verification_error)),
          "verify arithmetic bytecode");
    CHECK(bal_vm_execute(&program, &result), "execute arithmetic");
    CHECK(fabs(result.value - 10.0) < 1e-12, "arithmetic result is 10");
    return 0;
}

static int test_negation_and_addition(void) {
    BalBytecode program;
    BalVmResult result;
    bal_bytecode_init(&program);
    int value = bal_bytecode_add_constant(&program, 4.5);
    CHECK(value == 0, "first constant index");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, value), "emit constant");
    CHECK(bal_bytecode_emit(&program, BAL_BC_NEGATE, 0), "emit negate");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, value), "emit second constant");
    CHECK(bal_bytecode_emit(&program, BAL_BC_ADD, 0), "emit add");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit return");
    CHECK(bal_vm_execute(&program, &result), "execute negation");
    CHECK(fabs(result.value) < 1e-12, "negation result is zero");
    return 0;
}

static int test_errors(void) {
    BalBytecode program;
    BalVmResult result;
    bal_bytecode_init(&program);
    CHECK(bal_bytecode_emit(&program, BAL_BC_ADD, 0), "emit invalid add");
    CHECK(!bal_vm_execute(&program, &result), "underflow rejected");
    CHECK(strcmp(result.error, "operand stack underflow") == 0, "underflow message");

    bal_bytecode_init(&program);
    int a = bal_bytecode_add_constant(&program, 7.0);
    int zero = bal_bytecode_add_constant(&program, 0.0);
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, a), "emit dividend");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, zero), "emit zero");
    CHECK(bal_bytecode_emit(&program, BAL_BC_DIVIDE, 0), "emit divide");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit return");
    CHECK(!bal_vm_execute(&program, &result), "division by zero rejected");
    CHECK(strcmp(result.error, "division by zero") == 0, "division message");

    bal_bytecode_init(&program);
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, 999), "emit bad constant");
    CHECK(!bal_vm_execute(&program, &result), "bad constant rejected");
    CHECK(strcmp(result.error, "constant index out of range") == 0, "constant message");

    bal_bytecode_init(&program);
    program.instruction_count = BAL_BC_MAX_INSTRUCTIONS + 1;
    CHECK(!bal_bytecode_verify(&program, result.error, sizeof(result.error)),
          "oversized instruction stream rejected");
    CHECK(strcmp(result.error, "instruction count exceeds limit") == 0,
          "instruction limit message");
    bal_bytecode_init(&program);
    int loop_zero = bal_bytecode_add_constant(&program, 1.0);
    int one = bal_bytecode_add_constant(&program, 1.0);
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, loop_zero), "emit loop condition");
    CHECK(bal_bytecode_emit(&program, BAL_BC_JUMP_IF_FALSE, 3), "emit loop exit branch");
    CHECK(bal_bytecode_emit(&program, BAL_BC_JUMP, 0), "emit infinite loop back-edge");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, one), "emit return value");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit reachable return");
    CHECK(!bal_vm_execute(&program, &result), "execution budget rejects infinite loop");
    CHECK(strcmp(result.error, "execution step limit exceeded") == 0, "execution budget message");
    return 0;
}

static int test_function_call_frame(void) {
    BalBytecode program;
    BalVmResult result;
    bal_bytecode_init(&program);
    int seven = bal_bytecode_add_constant(&program, 7.0);
    int two = bal_bytecode_add_constant(&program, 2.0);
    CHECK(seven == 0 && two == 1, "function constants");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, seven), "push function argument");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CALL, 0), "call function zero");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "return main result");
    program.main_end = program.instruction_count;
    CHECK(bal_bytecode_emit(&program, BAL_BC_LOAD_LOCAL, 0), "load function parameter");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, two), "push function multiplier");
    CHECK(bal_bytecode_emit(&program, BAL_BC_MULTIPLY, 0), "multiply function value");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "return function result");
    CHECK(bal_bytecode_add_function(&program, 3, 7, 1, 1) == 0, "register function metadata");
    CHECK(bal_vm_execute(&program, &result), "execute function call");
    CHECK(fabs(result.value - 14.0) < 1e-12, "function call returns 14");
    return 0;
}

static int test_call_frame_limit(void) {
    BalBytecode program;
    BalVmResult result;
    bal_bytecode_init(&program);
    int one = bal_bytecode_add_constant(&program, 1.0);
    CHECK(one == 0, "recursion seed constant");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, one), "push recursion argument");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CALL, 0), "enter recursive function");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "return recursive result");
    program.main_end = program.instruction_count;
    CHECK(bal_bytecode_emit(&program, BAL_BC_LOAD_LOCAL, 0), "load recursive argument");
    CHECK(bal_bytecode_emit(&program, BAL_BC_CALL, 0), "recursive call instruction");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "recursive return");
    CHECK(bal_bytecode_add_function(&program, 3, 6, 1, 1) == 0, "register recursive function");
    CHECK(!bal_vm_execute(&program, &result), "recursion must stop at frame limit");
    CHECK(strcmp(result.error, "call frame limit exceeded") == 0, "call frame limit message");
    return 0;
}

static int test_bad_function_metadata(void) {
    BalBytecode program;
    char error[128];
    bal_bytecode_init(&program);
    (void)bal_bytecode_add_constant(&program, 1.0);
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, 0), "emit main constant");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit main return");
    program.main_end = 2;
    CHECK(bal_bytecode_emit(&program, BAL_BC_CONSTANT, 0), "emit function constant");
    CHECK(bal_bytecode_emit(&program, BAL_BC_RETURN, 0), "emit function return");
    CHECK(bal_bytecode_add_function(&program, 2, 4, 0, 0) == 0, "register zero-arg function");
    program.functions[0].end = 99;
    CHECK(!bal_bytecode_verify(&program, error, sizeof(error)), "reject invalid function end");
    CHECK(strcmp(error, "invalid function metadata") == 0, "invalid function metadata message");
    return 0;
}

int main(void) {
    CHECK(test_arithmetic() == 0, "arithmetic suite");
    CHECK(test_negation_and_addition() == 0, "unary suite");
    CHECK(test_errors() == 0, "error suite");
    CHECK(test_function_call_frame() == 0, "function call-frame suite");
    CHECK(test_bad_function_metadata() == 0, "function metadata suite");
    CHECK(test_call_frame_limit() == 0, "call frame limit suite");
    puts("BAL bytecode VM foundation tests passed.");
    return 0;
}
