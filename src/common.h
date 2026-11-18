#ifndef LZW_COMMON_H
#define LZW_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Identificador mágico de arquivo comprimido (4 bytes) */
#define LZW_MAGIC "LZW1"
#define LZW_MAGIC_LEN 4

/* Configurações fundamentais da versão básica de 12 bits */
#define LZW_DEFAULT_BITS 12
#define LZW_MAX_CODES (1U << LZW_DEFAULT_BITS) /* 4096 */
#define LZW_ROOT_CODES 256                     /* Códigos 0 a 255 (bytes isolados) */
#define LZW_FIRST_DICT_CODE 256                /* Primeiro código composto */
#define LZW_INVALID_CODE 0xFFFFU

/* Estratégias de tratamento de dicionário cheio */
typedef enum {
    LZW_STRATEGY_FREEZE = 0, /* Congela o dicionário e usa apenas códigos já aprendidos */
    LZW_STRATEGY_RESET  = 1  /* Limpa o dicionário mantendo apenas raízes (0..255) */
} LzwStrategy;

/* Cabeçalho binário gravado no início do arquivo comprimido (16 bytes) */
#pragma pack(push, 1)
typedef struct {
    char magic[4];           /* "LZW1" */
    uint8_t bit_width;       /* Largura dos códigos (ex: 12) */
    uint8_t strategy;        /* Estratégia de dicionário cheio (0=Freeze, 1=Reset) */
    uint16_t reserved;       /* Reservado para alinhamento / extensões futuras (0) */
    uint64_t original_size;  /* Tamanho original do arquivo em bytes (descarte de padding) */
} LzwHeader;
#pragma pack(pop)

/* Modos de operação do programa */
typedef enum {
    LZW_MODE_NONE = 0,
    LZW_MODE_COMPRESS,
    LZW_MODE_DECOMPRESS
} LzwMode;

/* Configuração de execução passada via CLI */
typedef struct {
    LzwMode mode;
    bool debug;
    const char *input_path;
    const char *output_path;
} LzwConfig;

#ifdef __cplusplus
}
#endif

#endif /* LZW_COMMON_H */

