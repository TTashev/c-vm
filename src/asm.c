#include "asm.h"
#include "isa.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static AsmResult asm_fail(size_t line, const char *fmt, ...) {
    AsmResult res;
    memset(&res, 0, sizeof(res));
    res.ok = false;
    res.error_line = line;

    va_list args;
    va_start(args, fmt);
    vsnprintf(res.error_msg, sizeof(res.error_msg), fmt, args);
    va_end(args);
    return res;
}

static bool str_ieq(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static const char *skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\r') {
        p++;
    }
    return p;
}

typedef enum TokenStatus {
    TOK_NONE = 0,
    TOK_OK,
    TOK_TOO_LONG
} TokenStatus;

static TokenStatus next_token(const char **cursor, char *buf, size_t buf_size) {
    const char *p = skip_ws(*cursor);
    if (*p == ',') {
        p = skip_ws(p + 1);
    }
    if (*p == '\0' || *p == '\n' || *p == ';' || *p == '#') {
        *cursor = p;
        return TOK_NONE;
    }

    size_t len = 0;
    bool overflow = false;
    while (*p != '\0' && *p != '\n' && *p != '\r' &&
           *p != ' ' && *p != '\t' && *p != ',' &&
           *p != ';' && *p != '#') {
        if (len + 1 < buf_size) {
            buf[len++] = *p;
        } else {
            overflow = true;
        }
        p++;
    }
    buf[len] = '\0';
    *cursor = p;
    if (overflow) {
        return TOK_TOO_LONG;
    }
    return len > 0 ? TOK_OK : TOK_NONE;
}

static bool parse_register(const char *tok, uint8_t *out_reg) {
    if ((tok[0] != 'R' && tok[0] != 'r') || tok[1] == '\0') {
        return false;
    }
    char *end = NULL;
    errno = 0;
    long val = strtol(tok + 1, &end, 10);
    if (errno != 0 || end == tok + 1 || *end != '\0') {
        return false;
    }
    if (val < 0 || val >= (long)VM_NUM_REGS) {
        return false;
    }
    *out_reg = (uint8_t)val;
    return true;
}

static bool parse_imm16(const char *tok, int16_t *out_imm) {
    if (tok[0] == '\0') {
        return false;
    }
    const char *digits = tok;
    if (*digits == '+' || *digits == '-') {
        digits++;
    }
    int base = 10;
    if (digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
        if (digits[2] == '\0') {
            return false;
        }
        base = 16;
    }
    char *end = NULL;
    errno = 0;
    long val = strtol(tok, &end, base);
    if (errno != 0 || end == tok || *end != '\0') {
        return false;
    }
    if (val < INT16_MIN || val > INT16_MAX) {
        return false;
    }
    *out_imm = (int16_t)val;
    return true;
}

static bool has_trailing_tokens(const char *cursor) {
    const char *p = skip_ws(cursor);
    return !(*p == '\0' || *p == '\n' || *p == ';' || *p == '#');
}

static const char *advance_to_next_line(const char *p) {
    while (*p != '\0' && *p != '\n') {
        p++;
    }
    if (*p == '\n') {
        p++;
    }
    return p;
}

AsmResult asm_assemble(const char *source, uint32_t *out_words, size_t max_words) {
    if (source == NULL || (out_words == NULL && max_words > 0)) {
        return asm_fail(0, "null argument");
    }

    size_t count = 0;
    size_t line = 1;
    const char *p = source;

    if ((unsigned char)p[0] == 0xEFu &&
        (unsigned char)p[1] == 0xBBu &&
        (unsigned char)p[2] == 0xBFu) {
        p += 3;
    }

    while (*p != '\0') {
        const char *cursor = p;
        char op_tok[32];

        TokenStatus op_status = next_token(&cursor, op_tok, sizeof(op_tok));
        if (op_status == TOK_NONE) {
            p = advance_to_next_line(cursor);
            line++;
            continue;
        }
        if (op_status == TOK_TOO_LONG) {
            return asm_fail(line, "instruction token too long");
        }

        if (count >= max_words) {
            return asm_fail(line, "program exceeds buffer capacity (%zu words)", max_words);
        }

        char arg1[32];
        char arg2[32];
        uint32_t word = 0;

        if (str_ieq(op_tok, "NOP")) {
            word = isa_encode(OP_NOP, 0, 0, 0);
        } else if (str_ieq(op_tok, "HALT")) {
            word = isa_encode(OP_HALT, 0, 0, 0);
        } else if (str_ieq(op_tok, "LOADI") || str_ieq(op_tok, "ADDI") || str_ieq(op_tok, "SUBI")) {
            uint8_t op = str_ieq(op_tok, "LOADI") ? OP_LOADI
                       : str_ieq(op_tok, "ADDI")  ? OP_ADDI
                                                  : OP_SUBI;
            uint8_t rd = 0;
            int16_t imm = 0;
            TokenStatus s1 = next_token(&cursor, arg1, sizeof(arg1));
            if (s1 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s1 != TOK_OK || !parse_register(arg1, &rd)) {
                return asm_fail(line, "%s expects destination register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            TokenStatus s2 = next_token(&cursor, arg2, sizeof(arg2));
            if (s2 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s2 != TOK_OK || !parse_imm16(arg2, &imm)) {
                return asm_fail(line, "%s expects 16-bit signed immediate (%d..%d)", op_tok, INT16_MIN, INT16_MAX);
            }
            word = isa_encode(op, rd, 0, imm);
        } else if (str_ieq(op_tok, "MOV") || str_ieq(op_tok, "ADD") || str_ieq(op_tok, "SUB")) {
            uint8_t op = str_ieq(op_tok, "MOV") ? OP_MOV
                       : str_ieq(op_tok, "ADD") ? OP_ADD
                                                : OP_SUB;
            uint8_t rd = 0;
            uint8_t rs = 0;
            TokenStatus s1 = next_token(&cursor, arg1, sizeof(arg1));
            if (s1 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s1 != TOK_OK || !parse_register(arg1, &rd)) {
                return asm_fail(line, "%s expects destination register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            TokenStatus s2 = next_token(&cursor, arg2, sizeof(arg2));
            if (s2 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s2 != TOK_OK || !parse_register(arg2, &rs)) {
                return asm_fail(line, "%s expects source register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            word = isa_encode(op, rd, rs, 0);
        } else {
            return asm_fail(line, "unknown instruction '%s'", op_tok);
        }

        if (has_trailing_tokens(cursor)) {
            return asm_fail(line, "unexpected trailing tokens after '%s'", op_tok);
        }

        out_words[count++] = word;
        p = advance_to_next_line(cursor);
        line++;
    }

    AsmResult res;
    memset(&res, 0, sizeof(res));
    res.ok = true;
    res.word_count = count;
    return res;
}
