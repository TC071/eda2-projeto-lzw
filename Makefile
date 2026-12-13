# Makefile para o projeto lzw_tool
# MATA54 - Algoritmos e Estruturas de Dados II - UFBA 2026.2

CC := gcc
CFLAGS ?= -O3
override CFLAGS += -Wall -Wextra -std=c11 -I./src -MMD -MP
LDFLAGS ?=

# Nome do executavel exigido na raiz do projeto
TARGET := lzw_tool

# Fontes, Objetos e Dependencias
SRCS := src/main.c \
        src/bitio.c \
        src/fileutil.c \
        src/lzw_debug.c \
        src/lzw_hash.c \
        src/lzw_dict.c \
        src/lzw_compress.c \
        src/lzw_decompress.c

OBJS := $(SRCS:.c=.o)
DEPS := $(OBJS:.o=.d)

ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
endif

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

-include $(DEPS)

clean:
ifeq ($(OS),Windows_NT)
	@if exist lzw_tool.exe del /Q /F lzw_tool.exe
	@if exist lzw_tool del /Q /F lzw_tool
	@if exist tests\tmp rmdir /S /Q tests\tmp
	@for %%f in ($(subst /,\,$(OBJS)) $(subst /,\,$(DEPS))) do @if exist "%%f" del /Q /F "%%f"
else
	@rm -rf $(OBJS) $(DEPS) $(TARGET) $(TARGET).exe tests/tmp tests/*.lzw tests/*_restaurado.*
endif

test: $(TARGET)
ifeq ($(OS),Windows_NT)
	@set "PSModulePath=" && powershell -NoProfile -ExecutionPolicy Bypass -File tests/run_tests.ps1 $(if $(OUT),-o "$(OUT)",)
else
	@bash tests/run_tests.sh $(if $(OUT),-o "$(OUT)",)
endif
