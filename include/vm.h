#ifndef CVM_VM_H
#define CVM_VM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "isa.h"

#define VM_MAX_PROGRAM_WORDS 4096u

typedef enum VMStatus {
    VM_OK = 0,
    VM_HALTED,
    VM_ERR_NULL_ARG,
    VM_ERR_PROGRAM_TOO_LARGE,
    VM_ERR_PC_OUT_OF_BOUNDS,
    VM_ERR_INVALID_OPCODE,
    VM_ERR_INVALID_REGISTER,
    VM_ERR_STEP_LIMIT
} VMStatus;

enum VMFlag {
    VM_FLAG_ZERO = 1u << 0,
    VM_FLAG_NEG  = 1u << 1
};

typedef struct VM {
    int32_t regs[VM_NUM_REGS];
    uint32_t pc;
    uint32_t flags;
    uint32_t code[VM_MAX_PROGRAM_WORDS];
    size_t code_len;
    uint64_t steps;
    bool halted;
    bool trace;
    FILE *trace_out;
} VM;

void vm_init(VM *vm);
VMStatus vm_load(VM *vm, const uint32_t *program, size_t word_count);
VMStatus vm_step(VM *vm);
VMStatus vm_run(VM *vm, uint64_t max_steps);
const char *vm_status_str(VMStatus status);
void vm_dump_state(const VM *vm, FILE *out);

#endif
