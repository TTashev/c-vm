
; Sum numbers from 1 to 10
; x86-64 Linux, NASM syntax

section .data
    message db "Sum = %d", 10, 0

section .text
    global main
    extern printf

main:
    push rbp
    mov rbp, rsp

    xor eax, eax        ; eax = 0 (sum)
    mov ecx, 1          ; ecx = 1 (counter)

loop_start:
    add eax, ecx        ; sum += counter
    inc ecx             ; counter++

    push rcx            ; save counter — printf (caller-saved regs) may clobber rcx

    mov rdi, message
    mov esi, ecx
    xor eax, eax
    call printf

    pop rcx             ; restore counter after the call

    cmp ecx, 10         ; compare counter with 10
    jle loop_start      ; jump if counter <= 10

    ; Return 0
    xor eax, eax
    pop rbp
    ret

