# c-vm

A layered, register-based virtual machine and text assembler written in standard C11 with zero external dependencies.

## Architecture

- **ISA (`include/isa.h`)**: Fixed-width 32-bit instructions (`[8-bit opcode | 4-bit rd | 4-bit rs | 16-bit signed imm]`) and 8 `int32_t` registers (`R0`–`R7`).
- **VM Core (`include/vm.h`, `src/vm.c`)**: Fetch-decode-execute loop, `Z`/`N` flags, two's-complement wraparound arithmetic, step-limit guard, and structured trap codes.
- **Text Assembler (`include/asm.h`, `src/asm.c`)**: Parses `.asm` text into VM bytecode with `;`/`#` comments and line-numbered diagnostics.
- **CLI (`src/main.c`)**: Assembles and runs `.asm` files with optional `--trace` execution output.

## Initial Instruction Set

| Mnemonic | Operands | Operation |
| :--- | :--- | :--- |
| `NOP` | — | No operation |
| `HALT` | — | Stop execution |
| `LOADI` | `Rd, imm16` | `Rd = imm16` |
| `MOV` | `Rd, Rs` | `Rd = Rs` |
| `ADD` | `Rd, Rs` | `Rd = Rd + Rs` |
| `SUB` | `Rd, Rs` | `Rd = Rd - Rs` |
| `ADDI` | `Rd, imm16` | `Rd = Rd + imm16` |
| `SUBI` | `Rd, imm16` | `Rd = Rd - imm16` |

## Build & Run

### Linux / macOS
```bash
make
make test
./cvm --trace examples/arithmetic.asm
```

### Windows (PowerShell + MinGW GCC)
```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 -Iinclude -o cvm.exe src/main.c src/vm.c src/asm.c
gcc -std=c11 -Wall -Wextra -Werror -O2 -Iinclude -o test_vm.exe tests/test_vm.c src/vm.c src/asm.c
.\test_vm.exe
.\cvm.exe --trace examples\arithmetic.asm
```

## Planned Layers
1. Control flow & memory (`CMP`, `JMP`/`JZ`/`JNZ`, labels, RAM `LOAD`/`STORE`, stack `PUSH`/`POP`, `CALL`/`RET`)
2. Disassembler, syscalls/I/O, macros & directives (`.const`, `.data`)
3. Higher-level IR / compiler targeting the assembly
