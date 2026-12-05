#include "asm.h"
#include "vm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file_all(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return NULL;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }

    char *buf = (char *)malloc((size_t)size + 1u);
    if (buf == NULL) {
        fclose(fp);
        return NULL;
    }

    size_t read_bytes = fread(buf, 1u, (size_t)size, fp);
    fclose(fp);
    if (read_bytes != (size_t)size) {
        free(buf);
        return NULL;
    }
    buf[size] = '\0';
    return buf;
}

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [--trace] <program.asm>\n", prog);
}

int main(int argc, char **argv) {
    bool trace = false;
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--trace") == 0) {
            trace = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (path == NULL) {
            path = argv[i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (path == NULL) {
        print_usage(argv[0]);
        return 1;
    }

    char *source = read_file_all(path);
    if (source == NULL) {
        fprintf(stderr, "error: could not read '%s'\n", path);
        return 1;
    }

    uint32_t program[VM_MAX_PROGRAM_WORDS];
    AsmResult assembled = asm_assemble(source, program, VM_MAX_PROGRAM_WORDS);
    free(source);

    if (!assembled.ok) {
        fprintf(stderr, "%s:%zu: assembly error: %s\n", path, assembled.error_line, assembled.error_msg);
        return 1;
    }

    VM vm;
    VMStatus status = vm_load(&vm, program, assembled.word_count);
    if (status != VM_OK) {
        fprintf(stderr, "error: failed to load program (%s)\n", vm_status_str(status));
        return 1;
    }

    vm.trace = trace;
    vm.trace_out = stdout;

    status = vm_run(&vm, 1000000u);
    printf("STATUS=%s\n", vm_status_str(status));
    vm_dump_state(&vm, stdout);

    return (status == VM_HALTED) ? 0 : 1;
}
