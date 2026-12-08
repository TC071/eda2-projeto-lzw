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
#define LZW_HEADER_SIZE 16U

/* Tamanho de buffer de E/S para arquivos grandes (64 KB) */
#define LZW_IO_BUFFER_SIZE (64U * 1024U)

/* Configurações fundamentais da versão básica de 12 bits */
#define LZW_DEFAULT_BITS 12
#define LZW_MAX_CODES (1U << LZW_DEFAULT_BITS) /* 4096 */
#define LZW_ROOT_CODES 256                     /* Códigos 0 a 255 (bytes isolados) */
#define LZW_FIRST_DICT_CODE 256                /* Primeiro código composto */
#define LZW_INVALID_CODE 0xFFFFU

/* Estratégias de tratamento de dicionário cheio */
typedef enum {
    LZW_STRATEGY_FREEZE = 0, /* Congela o dicionário e usa apenas códigos já aprendidos */
    LZW_STRATEGY_RESET  = 1  /* Reservado para extensão futura (Reset do dicionário) */
} LzwStrategy;

/* Cabeçalho binário gravado no início do arquivo comprimido (16 bytes) */
#pragma pack(push, 1)
typedef struct {
    char magic[4];           /* "LZW1" */
    uint8_t bit_width;       /* Largura dos códigos (12) */
    uint8_t strategy;        /* Estratégia de dicionário cheio (0=Freeze) */
    uint16_t reserved;       /* Reservado para alinhamento / extensões futuras (0) */
    uint64_t original_size;  /* Tamanho original do arquivo em bytes (descarte de padding) */
} LzwHeader;
#pragma pack(pop)

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(LzwHeader) == LZW_HEADER_SIZE, "LzwHeader deve ter exatamente 16 bytes");
#endif

/* Serializa cabeçalho LzwHeader em ordem little-endian independente da arquitetura */
static inline bool lzw_header_write(FILE *out, const LzwHeader *header) {
    if (!out || !header) return false;

    uint8_t buf[LZW_HEADER_SIZE];
    buf[0] = (uint8_t)header->magic[0];
    buf[1] = (uint8_t)header->magic[1];
    buf[2] = (uint8_t)header->magic[2];
    buf[3] = (uint8_t)header->magic[3];
    buf[4] = header->bit_width;
    buf[5] = header->strategy;
    buf[6] = (uint8_t)(header->reserved & 0xFFU);
    buf[7] = (uint8_t)((header->reserved >> 8) & 0xFFU);

    for (int i = 0; i < 8; i++) {
        buf[8 + i] = (uint8_t)((header->original_size >> (8 * i)) & 0xFFULL);
    }

    return fwrite(buf, 1, LZW_HEADER_SIZE, out) == LZW_HEADER_SIZE;
}

/* Lê e desserializa cabeçalho LzwHeader em ordem little-endian */
static inline bool lzw_header_read(FILE *in, LzwHeader *header) {
    if (!in || !header) return false;

    uint8_t buf[LZW_HEADER_SIZE];
    if (fread(buf, 1, LZW_HEADER_SIZE, in) != LZW_HEADER_SIZE) {
        return false;
    }

    header->magic[0] = (char)buf[0];
    header->magic[1] = (char)buf[1];
    header->magic[2] = (char)buf[2];
    header->magic[3] = (char)buf[3];
    header->bit_width = buf[4];
    header->strategy = buf[5];
    header->reserved = (uint16_t)buf[6] | ((uint16_t)buf[7] << 8);

    uint64_t size = 0;
    for (int i = 0; i < 8; i++) {
        size |= ((uint64_t)buf[8 + i]) << (8 * i);
    }
    header->original_size = size;

    return true;
}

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

