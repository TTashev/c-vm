; Sample program: basic register arithmetic
LOADI R0, 42      ; R0 = 42
LOADI R1, 18      ; R1 = 18
ADD   R0, R1      ; R0 = 60
MOV   R2, R0      ; R2 = 60
SUBI  R2, 25      ; R2 = 35
ADDI  R1, -8      ; R1 = 10
SUB   R0, R2      ; R0 = 25
HALT
