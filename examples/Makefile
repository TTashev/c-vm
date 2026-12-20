TARGET  = using_loop
ASM     = $(TARGET).asm
OBJ     = $(TARGET).o

NASM    = nasm
NASMFLAGS = -f elf64

CC      = gcc
CFLAGS  = -no-pie

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $(TARGET)

$(OBJ): $(ASM)
	$(NASM) $(NASMFLAGS) $(ASM) -o $(OBJ)

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: clean
