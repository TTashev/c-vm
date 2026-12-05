#include "vm.h"

#include <inttypes.h>
#include <string.h>

static void vm_update_flags(VM *vm, int32_t value) {
    vm->flags = 0u;
    if (value == 0) {
        vm->flags |= VM_FLAG_ZERO;
    }
    if (value < 0) {
        vm->flags |= VM_FLAG_NEG;
    }
}

static void vm_compare_flags(VM *vm, int32_t lhs, int32_t rhs) {
    vm->flags = 0u;
    if (lhs == rhs) {
        vm->flags |= VM_FLAG_ZERO;
    } else if (lhs < rhs) {
        vm->flags |= VM_FLAG_NEG;
    }
}

static bool vm_reg_valid(uint8_t reg) {
    return reg < VM_NUM_REGS;
}

static void vm_trace_instr(const VM *vm, uint32_t pc, uint32_t instr) {
    if (!vm->trace || vm->trace_out == NULL) {
        return;
    }
    uint8_t op = isa_opcode(instr);
    uint8_t rd = isa_rd(instr);
    uint8_t rs = isa_rs(instr);
    int16_t imm = isa_imm(instr);
    uint16_t uimm = isa_uimm(instr);

    fprintf(vm->trace_out, "[%04" PRIu32 "] %-5s", pc, isa_opcode_name(op));
    switch (op) {
        case OP_LOADI:
        case OP_ADDI:
        case OP_SUBI:
        case OP_CMPI:
            fprintf(vm->trace_out, " R%u, %" PRId16 "\n", rd, imm);
            break;
        case OP_MOV:
        case OP_ADD:
        case OP_SUB:
        case OP_CMP:
            fprintf(vm->trace_out, " R%u, R%u\n", rd, rs);
            break;
        case OP_JMP:
        case OP_JZ:
        case OP_JNZ:
            fprintf(vm->trace_out, " %" PRIu16 "\n", uimm);
            break;
        default:
            fprintf(vm->trace_out, "\n");
            break;
    }
}

void vm_init(VM *vm) {
    if (vm == NULL) {
        return;
    }
    memset(vm, 0, sizeof(*vm));
}

VMStatus vm_load(VM *vm, const uint32_t *program, size_t word_count) {
    if (vm == NULL || (program == NULL && word_count > 0)) {
        return VM_ERR_NULL_ARG;
    }
    if (word_count > VM_MAX_PROGRAM_WORDS) {
        return VM_ERR_PROGRAM_TOO_LARGE;
    }

    vm_init(vm);
    if (word_count > 0) {
        memcpy(vm->code, program, word_count * sizeof(uint32_t));
    }
    vm->code_len = word_count;
    return VM_OK;
}

VMStatus vm_step(VM *vm) {
    if (vm == NULL) {
        return VM_ERR_NULL_ARG;
    }
    if (vm->halted) {
        return VM_HALTED;
    }
    if (vm->pc >= vm->code_len) {
        return VM_ERR_PC_OUT_OF_BOUNDS;
    }

    uint32_t current_pc = vm->pc;
    uint32_t instr = vm->code[current_pc];
    uint8_t op = isa_opcode(instr);
    uint8_t rd = isa_rd(instr);
    uint8_t rs = isa_rs(instr);
    int16_t imm = isa_imm(instr);

    vm_trace_instr(vm, current_pc, instr);
    vm->pc++;
    vm->steps++;

    switch (op) {
        case OP_NOP:
            return VM_OK;

        case OP_HALT:
            vm->halted = true;
            return VM_HALTED;

        case OP_LOADI:
            if (!vm_reg_valid(rd)) {
                return VM_ERR_INVALID_REGISTER;
            }
            vm->regs[rd] = (int32_t)imm;
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;

        case OP_MOV:
            if (!vm_reg_valid(rd) || !vm_reg_valid(rs)) {
                return VM_ERR_INVALID_REGISTER;
            }
            vm->regs[rd] = vm->regs[rs];
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;

        case OP_ADD: {
            if (!vm_reg_valid(rd) || !vm_reg_valid(rs)) {
                return VM_ERR_INVALID_REGISTER;
            }
            uint32_t result = (uint32_t)vm->regs[rd] + (uint32_t)vm->regs[rs];
            vm->regs[rd] = (int32_t)result;
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;
        }

        case OP_SUB: {
            if (!vm_reg_valid(rd) || !vm_reg_valid(rs)) {
                return VM_ERR_INVALID_REGISTER;
            }
            uint32_t result = (uint32_t)vm->regs[rd] - (uint32_t)vm->regs[rs];
            vm->regs[rd] = (int32_t)result;
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;
        }

        case OP_ADDI: {
            if (!vm_reg_valid(rd)) {
                return VM_ERR_INVALID_REGISTER;
            }
            uint32_t result = (uint32_t)vm->regs[rd] + (uint32_t)(int32_t)imm;
            vm->regs[rd] = (int32_t)result;
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;
        }

        case OP_SUBI: {
            if (!vm_reg_valid(rd)) {
                return VM_ERR_INVALID_REGISTER;
            }
            uint32_t result = (uint32_t)vm->regs[rd] - (uint32_t)(int32_t)imm;
            vm->regs[rd] = (int32_t)result;
            vm_update_flags(vm, vm->regs[rd]);
            return VM_OK;
        }

        case OP_CMP:
            if (!vm_reg_valid(rd) || !vm_reg_valid(rs)) {
                return VM_ERR_INVALID_REGISTER;
            }
            vm_compare_flags(vm, vm->regs[rd], vm->regs[rs]);
            return VM_OK;

        case OP_CMPI:
            if (!vm_reg_valid(rd)) {
                return VM_ERR_INVALID_REGISTER;
            }
            vm_compare_flags(vm, vm->regs[rd], (int32_t)imm);
            return VM_OK;

        case OP_JMP: {
            uint16_t target = isa_uimm(instr);
            if (target >= vm->code_len) {
                return VM_ERR_PC_OUT_OF_BOUNDS;
            }
            vm->pc = target;
            return VM_OK;
        }

        case OP_JZ: {
            if ((vm->flags & VM_FLAG_ZERO) != 0u) {
                uint16_t target = isa_uimm(instr);
                if (target >= vm->code_len) {
                    return VM_ERR_PC_OUT_OF_BOUNDS;
                }
                vm->pc = target;
            }
            return VM_OK;
        }

        case OP_JNZ: {
            if ((vm->flags & VM_FLAG_ZERO) == 0u) {
                uint16_t target = isa_uimm(instr);
                if (target >= vm->code_len) {
                    return VM_ERR_PC_OUT_OF_BOUNDS;
                }
                vm->pc = target;
            }
            return VM_OK;
        }

        default:
            return VM_ERR_INVALID_OPCODE;
    }
}

VMStatus vm_run(VM *vm, uint64_t max_steps) {
    if (vm == NULL) {
        return VM_ERR_NULL_ARG;
    }
    if (vm->halted) {
        return VM_HALTED;
    }

    uint64_t executed = 0;
    while (true) {
        if (max_steps > 0 && executed >= max_steps) {
            return VM_ERR_STEP_LIMIT;
        }
        VMStatus status = vm_step(vm);
        executed++;
        if (status != VM_OK) {
            return status;
        }
    }
}

const char *vm_status_str(VMStatus status) {
    switch (status) {
        case VM_OK:                    return "OK";
        case VM_HALTED:                return "HALTED";
        case VM_ERR_NULL_ARG:          return "NULL_ARG";
        case VM_ERR_PROGRAM_TOO_LARGE: return "PROGRAM_TOO_LARGE";
        case VM_ERR_PC_OUT_OF_BOUNDS:  return "PC_OUT_OF_BOUNDS";
        case VM_ERR_INVALID_OPCODE:    return "INVALID_OPCODE";
        case VM_ERR_INVALID_REGISTER:  return "INVALID_REGISTER";
        case VM_ERR_STEP_LIMIT:        return "STEP_LIMIT";
        default:                       return "UNKNOWN_STATUS";
    }
}

void vm_dump_state(const VM *vm, FILE *out) {
    if (vm == NULL || out == NULL) {
        return;
    }
    fprintf(out, "PC=%" PRIu32 " STEPS=%" PRIu64 " FLAGS=[%c%c] HALTED=%s\n",
            vm->pc,
            vm->steps,
            (vm->flags & VM_FLAG_ZERO) ? 'Z' : '-',
            (vm->flags & VM_FLAG_NEG) ? 'N' : '-',
            vm->halted ? "true" : "false");
    for (uint8_t i = 0; i < VM_NUM_REGS; i++) {
        fprintf(out, "R%u=%-11" PRId32 "%s", i, vm->regs[i], (i % 4 == 3) ? "\n" : " ");
    }
}
