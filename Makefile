# Makefile para o projeto lzw_tool
# MATA54 - Algoritmos e Estruturas de Dados II - UFBA 2026.2

CC := gcc
CFLAGS ?= -Wall -Wextra -O3 -std=c11 -I./src -I./include
LDFLAGS ?=

# Nome do executável exigido na raiz do projeto
TARGET = lzw_tool

# Fontes e Objetos
SRCS = src/main.c \
       src/bitio.c \
       src/lzw_hash.c \
       src/lzw_dict.c \
       src/lzw_compress.c \
       src/lzw_decompress.c

OBJS = $(SRCS:.c=.o)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@rm -f $(OBJS) $(TARGET) $(TARGET).exe tests/*.lzw tests/*_restaurado.* 2>/dev/null || del /Q /F $(subst /,\,$(OBJS)) $(TARGET) $(TARGET).exe 2>nul || true

test: $(TARGET)
	@bash tests/run_tests.sh || powershell -ExecutionPolicy Bypass -File tests/run_tests.ps1
