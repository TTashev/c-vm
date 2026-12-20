; Print "Sum" 10 times
; x86-64 Linux, NASM syntax

section .data
    message db "Sum: %d", 10, 0

section .text
    global main
    extern printf

main:
    push rbp
    mov rbp, rsp
    sub rsp, 8          ; keep rsp 16-byte aligned before calls

    mov ecx, 10         ; ecx = loop counter, used implicitly by `loop`

loop_start:
    push rcx            ; save counter — printf (caller-saved regs) may clobber rcx

    mov rdi, message
    mov esi, ecx
    xor eax, eax
    call printf

    pop rcx             ; restore counter after the call

    loop loop_start     ; dec ecx, jump to loop_start if ecx != 0 (falls through otherwise)

    xor eax, eax
    leave
    ret
