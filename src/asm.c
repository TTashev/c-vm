#include "asm.h"
#include "isa.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASM_MAX_LABELS    256u
#define ASM_MAX_TOKEN_LEN 32u

typedef struct AsmLabel {
    char name[ASM_MAX_TOKEN_LEN];
    uint16_t addr;
} AsmLabel;

typedef struct AsmLabelTable {
    AsmLabel items[ASM_MAX_LABELS];
    size_t count;
} AsmLabelTable;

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

static TokenStatus next_token(const char **cursor, char *buf, size_t buf_size, bool allow_comma) {
    const char *p = skip_ws(*cursor);
    if (*p == ',') {
        if (allow_comma) {
            p = skip_ws(p + 1);
        } else {
            if (buf_size >= 2) {
                buf[0] = ',';
                buf[1] = '\0';
            }
            *cursor = p + 1;
            return TOK_OK;
        }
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
        char ch = *p++;
        if (ch == ':') {
            break;
        }
    }
    buf[len] = '\0';
    *cursor = p;
    if (overflow) {
        return TOK_TOO_LONG;
    }
    return len > 0 ? TOK_OK : TOK_NONE;
}

static bool is_valid_label_name(const char *name) {
    if (name[0] == '\0') {
        return false;
    }
    if (!isalpha((unsigned char)name[0]) && name[0] != '_') {
        return false;
    }
    for (size_t i = 1; name[i] != '\0'; i++) {
        if (!isalnum((unsigned char)name[i]) && name[i] != '_') {
            return false;
        }
    }
    return true;
}

static bool is_label_def(const char *tok) {
    size_t len = strlen(tok);
    return len > 0 && tok[len - 1] == ':';
}

static bool label_find(const AsmLabelTable *tbl, const char *name, uint16_t *out_addr) {
    for (size_t i = 0; i < tbl->count; i++) {
        if (strcmp(tbl->items[i].name, name) == 0) {
            if (out_addr != NULL) {
                *out_addr = tbl->items[i].addr;
            }
            return true;
        }
    }
    return false;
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

static bool parse_uimm16(const char *tok, uint16_t *out_uimm) {
    if (tok[0] == '\0' || tok[0] == '-') {
        return false;
    }
    const char *digits = tok;
    if (*digits == '+') {
        digits++;
    }
    if (*digits == '\0') {
        return false;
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
    unsigned long val = strtoul(digits, &end, base);
    if (errno != 0 || end == digits || *end != '\0') {
        return false;
    }
    if (val > UINT16_MAX) {
        return false;
    }
    *out_uimm = (uint16_t)val;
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

static const char *skip_utf8_bom(const char *p) {
    if ((unsigned char)p[0] == 0xEFu &&
        (unsigned char)p[1] == 0xBBu &&
        (unsigned char)p[2] == 0xBFu) {
        return p + 3;
    }
    return p;
}

static AsmResult collect_labels(const char *source, size_t max_words, AsmLabelTable *tbl) {
    tbl->count = 0;
    size_t word_index = 0;
    size_t line = 1;
    const char *p = skip_utf8_bom(source);

    while (*p != '\0') {
        const char *cursor = p;
        char tok[ASM_MAX_TOKEN_LEN];

        TokenStatus st = next_token(&cursor, tok, sizeof(tok), false);
        while (st == TOK_OK && is_label_def(tok)) {
            size_t name_len = strlen(tok) - 1u;
            tok[name_len] = '\0';

            if (!is_valid_label_name(tok)) {
                return asm_fail(line, "invalid label name '%s'", tok);
            }
            if (word_index > UINT16_MAX) {
                return asm_fail(line, "label '%s' address exceeds 16-bit range", tok);
            }
            if (label_find(tbl, tok, NULL)) {
                return asm_fail(line, "duplicate label '%s'", tok);
            }
            if (tbl->count >= ASM_MAX_LABELS) {
                return asm_fail(line, "too many labels (max %u)", ASM_MAX_LABELS);
            }

            memcpy(tbl->items[tbl->count].name, tok, name_len + 1u);
            tbl->items[tbl->count].addr = (uint16_t)word_index;
            tbl->count++;

            st = next_token(&cursor, tok, sizeof(tok), false);
        }

        if (st == TOK_TOO_LONG) {
            return asm_fail(line, "instruction token too long");
        }
        if (st == TOK_OK) {
            if (word_index >= max_words) {
                return asm_fail(line, "program exceeds buffer capacity (%zu words)", max_words);
            }
            word_index++;
        }

        p = advance_to_next_line(cursor);
        line++;
    }

    AsmResult res;
    memset(&res, 0, sizeof(res));
    res.ok = true;
    res.word_count = word_index;
    return res;
}

AsmResult asm_assemble(const char *source, uint32_t *out_words, size_t max_words) {
    if (source == NULL || (out_words == NULL && max_words > 0)) {
        return asm_fail(0, "null argument");
    }

    AsmLabelTable labels;
    AsmResult pass1 = collect_labels(source, max_words, &labels);
    if (!pass1.ok) {
        return pass1;
    }

    size_t count = 0;
    size_t line = 1;
    const char *p = skip_utf8_bom(source);

    while (*p != '\0') {
        const char *cursor = p;
        char op_tok[ASM_MAX_TOKEN_LEN];

        TokenStatus op_status = next_token(&cursor, op_tok, sizeof(op_tok), false);
        while (op_status == TOK_OK && is_label_def(op_tok)) {
            op_status = next_token(&cursor, op_tok, sizeof(op_tok), false);
        }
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

        char arg1[ASM_MAX_TOKEN_LEN];
        char arg2[ASM_MAX_TOKEN_LEN];
        uint32_t word = 0;

        if (str_ieq(op_tok, "NOP")) {
            word = isa_encode(OP_NOP, 0, 0, 0);
        } else if (str_ieq(op_tok, "HALT")) {
            word = isa_encode(OP_HALT, 0, 0, 0);
        } else if (str_ieq(op_tok, "LOADI") || str_ieq(op_tok, "ADDI") ||
                   str_ieq(op_tok, "SUBI")  || str_ieq(op_tok, "CMPI")) {
            uint8_t op = str_ieq(op_tok, "LOADI") ? OP_LOADI
                       : str_ieq(op_tok, "ADDI")  ? OP_ADDI
                       : str_ieq(op_tok, "SUBI")  ? OP_SUBI
                                                  : OP_CMPI;
            uint8_t rd = 0;
            int16_t imm = 0;
            TokenStatus s1 = next_token(&cursor, arg1, sizeof(arg1), false);
            if (s1 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s1 != TOK_OK || !parse_register(arg1, &rd)) {
                return asm_fail(line, "%s expects destination register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            TokenStatus s2 = next_token(&cursor, arg2, sizeof(arg2), true);
            if (s2 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s2 != TOK_OK || !parse_imm16(arg2, &imm)) {
                return asm_fail(line, "%s expects 16-bit signed immediate (%d..%d)", op_tok, INT16_MIN, INT16_MAX);
            }
            word = isa_encode(op, rd, 0, imm);
        } else if (str_ieq(op_tok, "MOV") || str_ieq(op_tok, "ADD") ||
                   str_ieq(op_tok, "SUB") || str_ieq(op_tok, "CMP")) {
            uint8_t op = str_ieq(op_tok, "MOV") ? OP_MOV
                       : str_ieq(op_tok, "ADD") ? OP_ADD
                       : str_ieq(op_tok, "SUB") ? OP_SUB
                                                : OP_CMP;
            uint8_t rd = 0;
            uint8_t rs = 0;
            TokenStatus s1 = next_token(&cursor, arg1, sizeof(arg1), false);
            if (s1 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s1 != TOK_OK || !parse_register(arg1, &rd)) {
                return asm_fail(line, "%s expects destination register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            TokenStatus s2 = next_token(&cursor, arg2, sizeof(arg2), true);
            if (s2 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s2 != TOK_OK || !parse_register(arg2, &rs)) {
                return asm_fail(line, "%s expects source register R0..R%u", op_tok, VM_NUM_REGS - 1u);
            }
            word = isa_encode(op, rd, rs, 0);
        } else if (str_ieq(op_tok, "JMP") || str_ieq(op_tok, "JZ") || str_ieq(op_tok, "JNZ")) {
            uint8_t op = str_ieq(op_tok, "JMP") ? OP_JMP
                       : str_ieq(op_tok, "JZ")  ? OP_JZ
                                                : OP_JNZ;
            uint16_t target = 0;
            TokenStatus s1 = next_token(&cursor, arg1, sizeof(arg1), false);
            if (s1 == TOK_TOO_LONG) {
                return asm_fail(line, "operand token too long");
            }
            if (s1 != TOK_OK) {
                return asm_fail(line, "%s expects label or target address", op_tok);
            }
            if (!label_find(&labels, arg1, &target) && !parse_uimm16(arg1, &target)) {
                if (is_valid_label_name(arg1)) {
                    return asm_fail(line, "undefined label '%s'", arg1);
                }
                return asm_fail(line, "%s expects label or 16-bit unsigned address", op_tok);
            }
            word = isa_encode_uimm(op, 0, 0, target);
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
