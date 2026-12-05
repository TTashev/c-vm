#include "asm.h"
#include "isa.h"
#include "vm.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void test_isa_encoding(void) {
    uint32_t w = isa_encode(OP_LOADI, 3, 5, -1234);
    assert(isa_opcode(w) == OP_LOADI);
    assert(isa_rd(w) == 3);
    assert(isa_rs(w) == 5);
    assert(isa_imm(w) == -1234);

    uint8_t bytes[4];
    isa_write_u32_le(bytes, w);
    assert(isa_read_u32_le(bytes) == w);
}

static void test_basic_add_sub(void) {
    uint32_t prog[] = {
        isa_encode(OP_LOADI, 0, 0, 10),
        isa_encode(OP_LOADI, 1, 0, 25),
        isa_encode(OP_ADD,   0, 1, 0),   /* R0 = 35 */
        isa_encode(OP_MOV,   2, 0, 0),   /* R2 = 35 */
        isa_encode(OP_SUBI,  2, 0, 40),  /* R2 = -5 (NEG) */
        isa_encode(OP_ADDI,  2, 0, 5),   /* R2 = 0  (ZERO) */
        isa_encode(OP_SUB,   0, 1, 0),   /* R0 = 10 */
        isa_encode(OP_NOP,   0, 0, 0),
        isa_encode(OP_HALT,  0, 0, 0)
    };

    VM vm;
    assert(vm_load(&vm, prog, sizeof(prog) / sizeof(prog[0])) == VM_OK);
    assert(vm_run(&vm, 100) == VM_HALTED);
    assert(vm.regs[0] == 10);
    assert(vm.regs[1] == 25);
    assert(vm.regs[2] == 0);
    assert(vm.flags == 0u);
    assert(vm.steps == 9);
}

static void test_flags_zero_and_negative(void) {
    uint32_t prog[] = {
        isa_encode(OP_LOADI, 0, 0, 5),
        isa_encode(OP_SUBI,  0, 0, 10),  /* -5 -> NEG */
        isa_encode(OP_ADDI,  0, 0, 5),   /*  0 -> ZERO */
        isa_encode(OP_HALT,  0, 0, 0)
    };

    VM vm;
    assert(vm_load(&vm, prog, sizeof(prog) / sizeof(prog[0])) == VM_OK);

    assert(vm_step(&vm) == VM_OK);
    assert(vm.flags == 0u);

    assert(vm_step(&vm) == VM_OK);
    assert(vm.regs[0] == -5);
    assert((vm.flags & VM_FLAG_NEG) != 0u);
    assert((vm.flags & VM_FLAG_ZERO) == 0u);

    assert(vm_step(&vm) == VM_OK);
    assert(vm.regs[0] == 0);
    assert((vm.flags & VM_FLAG_ZERO) != 0u);
    assert((vm.flags & VM_FLAG_NEG) == 0u);

    assert(vm_step(&vm) == VM_HALTED);
}

static void test_signed_overflow_wraparound(void) {
    uint32_t prog[] = {
        isa_encode(OP_ADDI, 0, 0, 1),
        isa_encode(OP_HALT, 0, 0, 0)
    };

    VM vm;
    assert(vm_load(&vm, prog, sizeof(prog) / sizeof(prog[0])) == VM_OK);
    vm.regs[0] = INT32_MAX;

    assert(vm_run(&vm, 10) == VM_HALTED);
    assert(vm.regs[0] == INT32_MIN);
    assert((vm.flags & VM_FLAG_NEG) != 0u);
}

static void test_vm_traps(void) {
    VM vm;

    /* Invalid opcode */
    uint32_t bad_op[] = { isa_encode(0xFF, 0, 0, 0) };
    assert(vm_load(&vm, bad_op, 1) == VM_OK);
    assert(vm_run(&vm, 10) == VM_ERR_INVALID_OPCODE);

    /* Invalid register index (R8 out of 0..7) */
    uint32_t bad_reg[] = { isa_encode(OP_LOADI, 8, 0, 1) };
    assert(vm_load(&vm, bad_reg, 1) == VM_OK);
    assert(vm_run(&vm, 10) == VM_ERR_INVALID_REGISTER);

    /* Missing HALT -> PC out of bounds */
    uint32_t no_halt[] = { isa_encode(OP_NOP, 0, 0, 0) };
    assert(vm_load(&vm, no_halt, 1) == VM_OK);
    assert(vm_run(&vm, 10) == VM_ERR_PC_OUT_OF_BOUNDS);

    /* Step limit exceeded */
    uint32_t many_nops[] = {
        isa_encode(OP_NOP, 0, 0, 0),
        isa_encode(OP_NOP, 0, 0, 0),
        isa_encode(OP_HALT, 0, 0, 0)
    };
    assert(vm_load(&vm, many_nops, 3) == VM_OK);
    assert(vm_run(&vm, 2) == VM_ERR_STEP_LIMIT);
}

static void test_assembler_end_to_end(void) {
    const char *src =
        "; Basic arithmetic test\n"
        "loadi r0, 100\n"
        "LOADI R1, -35   # negative immediate\n"
        "ADD R0, R1      ; R0 = 65\n"
        "MOV R2, R0\n"
        "SUBI R2, 0x10   ; R2 = 49\n"
        "ADDI R2, 1      ; R2 = 50\n"
        "SUB R0, R2      ; R0 = 15\n"
        "LOADI R3, 010   ; zero-padded decimal = 10 (not octal 8)\n"
        "ADDI R3, 008    ; zero-padded decimal = 18\n"
        "NOP\n"
        "HALT\n";

    uint32_t words[64];
    AsmResult res = asm_assemble(src, words, 64);
    assert(res.ok);
    assert(res.word_count == 11);

    VM vm;
    assert(vm_load(&vm, words, res.word_count) == VM_OK);
    assert(vm_run(&vm, 100) == VM_HALTED);
    assert(vm.regs[0] == 15);
    assert(vm.regs[1] == -35);
    assert(vm.regs[2] == 50);
    assert(vm.regs[3] == 18);
    /* UTF-8 BOM at start of source should be ignored */
    const char *bom_src = "\xEF\xBB\xBF" "LOADI R0, 7\nHALT\n";
    AsmResult bom_res = asm_assemble(bom_src, words, 64);
    assert(bom_res.ok);
    assert(bom_res.word_count == 2);
    assert(vm_load(&vm, words, bom_res.word_count) == VM_OK);
    assert(vm_run(&vm, 10) == VM_HALTED);
    assert(vm.regs[0] == 7);
}

static void test_assembler_errors(void) {
    uint32_t words[8];

    AsmResult r1 = asm_assemble("LOADI R0, 1\nFOOBAR R0, 1\n", words, 8);
    assert(!r1.ok);
    assert(r1.error_line == 2);

    AsmResult r2 = asm_assemble("LOADI R9, 1\n", words, 8);
    assert(!r2.ok);
    assert(r2.error_line == 1);

    AsmResult r3 = asm_assemble("LOADI R0, 40000\n", words, 8);
    assert(!r3.ok);
    assert(r3.error_line == 1);

    AsmResult r4 = asm_assemble("NOP extra\n", words, 8);
    assert(!r4.ok);
    assert(r4.error_line == 1);

    AsmResult r5 = asm_assemble("NOP\nNOP\n", words, 1);
    assert(!r5.ok);
    assert(r5.error_line == 2);

    /* Overly long operand must fail instead of silently truncating to 0 */
    AsmResult r6 = asm_assemble("LOADI R0, 0x00000000000000000000000000000001\n", words, 8);
    assert(!r6.ok);
    assert(r6.error_line == 1);
}

int main(void) {
    test_isa_encoding();
    test_basic_add_sub();
    test_flags_zero_and_negative();
    test_signed_overflow_wraparound();
    test_vm_traps();
    test_assembler_end_to_end();
    test_assembler_errors();
    printf("All tests passed!\n");
    return 0;
}
