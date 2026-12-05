; Compute sum(1..10) = 55 in R0 using labels and conditional jumps
    LOADI R0, 0        ; sum = 0
    LOADI R1, 10       ; i = 10

loop:
    CMPI  R1, 0        ; if i == 0, exit loop
    JZ    done
    ADD   R0, R1       ; sum += i
    SUBI  R1, 1        ; i -= 1
    JMP   loop

done:
    HALT
