CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -Iinclude

ifeq ($(OS),Windows_NT)
	EXE := .exe
	RM := del /Q
else
	EXE :=
	RM := rm -f
endif

TARGET := cvm$(EXE)
TEST_BIN := test_vm$(EXE)

CORE_SRCS := src/vm.c src/asm.c

.PHONY: all test clean

all: $(TARGET)

$(TARGET): src/main.c $(CORE_SRCS) include/isa.h include/vm.h include/asm.h
	$(CC) $(CFLAGS) -o $@ src/main.c $(CORE_SRCS)

$(TEST_BIN): tests/test_vm.c $(CORE_SRCS) include/isa.h include/vm.h include/asm.h
	$(CC) $(CFLAGS) -o $@ tests/test_vm.c $(CORE_SRCS)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	$(RM) $(TARGET) $(TEST_BIN)
