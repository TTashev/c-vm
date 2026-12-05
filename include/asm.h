#ifndef CVM_ASM_H
#define CVM_ASM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct AsmResult {
    bool ok;
    size_t word_count;
    size_t error_line;
    char error_msg[128];
} AsmResult;

AsmResult asm_assemble(const char *source, uint32_t *out_words, size_t max_words);

#endif
