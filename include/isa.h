#ifndef CVM_ISA_H
#define CVM_ISA_H

#include <stddef.h>
#include <stdint.h>

#define VM_NUM_REGS 8u

typedef enum Opcode {
    OP_NOP   = 0x00,
    OP_HALT  = 0x01,
    OP_LOADI = 0x02,
    OP_MOV   = 0x03,
    OP_ADD   = 0x04,
    OP_SUB   = 0x05,
    OP_ADDI  = 0x06,
    OP_SUBI  = 0x07,
    OP_CMP   = 0x08,
    OP_CMPI  = 0x09,
    OP_JMP   = 0x0A,
    OP_JZ    = 0x0B,
    OP_JNZ   = 0x0C
} Opcode;

/*
 * Fixed-width 32-bit instruction layout:
 *   [31:24] opcode (8-bit)
 *   [23:20] rd     (4-bit destination register)
 *   [19:16] rs     (4-bit source register)
 *   [15:0]  imm16  (16-bit two's-complement signed immediate)
 */
static inline uint32_t isa_encode(uint8_t op, uint8_t rd, uint8_t rs, int16_t imm) {
    uint32_t uimm = (uint32_t)(uint16_t)imm;
    return ((uint32_t)op << 24) |
           (((uint32_t)rd & 0x0Fu) << 20) |
           (((uint32_t)rs & 0x0Fu) << 16) |
           uimm;
}

static inline uint32_t isa_encode_uimm(uint8_t op, uint8_t rd, uint8_t rs, uint16_t uimm) {
    return ((uint32_t)op << 24) |
           (((uint32_t)rd & 0x0Fu) << 20) |
           (((uint32_t)rs & 0x0Fu) << 16) |
           (uint32_t)uimm;
}

static inline uint8_t isa_opcode(uint32_t instr) {
    return (uint8_t)((instr >> 24) & 0xFFu);
}

static inline uint8_t isa_rd(uint32_t instr) {
    return (uint8_t)((instr >> 20) & 0x0Fu);
}

static inline uint8_t isa_rs(uint32_t instr) {
    return (uint8_t)((instr >> 16) & 0x0Fu);
}

static inline int16_t isa_imm(uint32_t instr) {
    return (int16_t)(uint16_t)(instr & 0xFFFFu);
}

static inline uint16_t isa_uimm(uint32_t instr) {
    return (uint16_t)(instr & 0xFFFFu);
}

static inline void isa_write_u32_le(uint8_t out[4], uint32_t value) {
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
    out[2] = (uint8_t)((value >> 16) & 0xFFu);
    out[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static inline uint32_t isa_read_u32_le(const uint8_t in[4]) {
    return ((uint32_t)in[0]) |
           ((uint32_t)in[1] << 8) |
           ((uint32_t)in[2] << 16) |
           ((uint32_t)in[3] << 24);
}

static inline const char *isa_opcode_name(uint8_t op) {
    switch (op) {
        case OP_NOP:   return "NOP";
        case OP_HALT:  return "HALT";
        case OP_LOADI: return "LOADI";
        case OP_MOV:   return "MOV";
        case OP_ADD:   return "ADD";
        case OP_SUB:   return "SUB";
        case OP_ADDI:  return "ADDI";
        case OP_SUBI:  return "SUBI";
        case OP_CMP:   return "CMP";
        case OP_CMPI:  return "CMPI";
        case OP_JMP:   return "JMP";
        case OP_JZ:    return "JZ";
        case OP_JNZ:   return "JNZ";
        default:       return "UNKNOWN";
    }
}

#endif
