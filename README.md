# c-vm

A layered, register-based virtual machine and text assembler written in standard C11 with zero external dependencies.

## Architecture

- **ISA (`include/isa.h`)**: Fixed-width 32-bit instructions (`[8-bit opcode | 4-bit rd | 4-bit rs | 16-bit signed imm]`) and 8 `int32_t` registers (`R0`–`R7`).
- **VM Core (`include/vm.h`, `src/vm.c`)**: Fetch-decode-execute loop, `Z`/`N` flags, two's-complement wraparound arithmetic, step-limit guard, and structured trap codes.
- **Text Assembler (`include/asm.h`, `src/asm.c`)**: Two-pass assembler parsing `.asm` text into VM bytecode with labels (`label:`), `;`/`#` comments, and line-numbered diagnostics.
- **CLI (`src/main.c`)**: Assembles and runs `.asm` files with optional `--trace` execution output.

## Instruction Set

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
| `CMP` | `Rd, Rs` | Set `Z` (`Rd == Rs`) / `N` (`Rd < Rs`) without modifying `Rd` |
| `CMPI` | `Rd, imm16` | Set `Z` (`Rd == imm16`) / `N` (`Rd < imm16`) without modifying `Rd` |
| `JMP` | `label \| addr` | Jump unconditionally to `label` or instruction index |
| `JZ` | `label \| addr` | Jump if `Z` flag is set |
| `JNZ` | `label \| addr` | Jump if `Z` flag is clear |

## Build & Run

### Linux / macOS
```bash
make
make test
./cvm --trace examples/sum_loop.asm
```

### Windows (PowerShell + MinGW GCC)
```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 -Iinclude -o cvm.exe src/main.c src/vm.c src/asm.c
gcc -std=c11 -Wall -Wextra -Werror -O2 -Iinclude -o test_vm.exe tests/test_vm.c src/vm.c src/asm.c
.\test_vm.exe
.\cvm.exe --trace examples\sum_loop.asm
```

## Planned Layers
1. Memory & stack (RAM `LOAD`/`STORE`, stack `SP`/`PUSH`/`POP`, `CALL`/`RET`)
2. Disassembler, syscalls/I/O, macros & directives (`.const`, `.data`)
3. Higher-level IR / compiler targeting the assembly
