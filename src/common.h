#ifndef LZW_COMMON_H
#define LZW_COMMON_H

#if !defined(_POSIX_C_SOURCE) && (defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)))
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__))
#include <sys/stat.h>
#endif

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

/* Cabeçalho binário gravado no início do arquivo comprimido (16 bytes naturalmente alinhados) */
typedef struct {
    char magic[4];           /* "LZW1" (offset 0..3) */
    uint8_t bit_width;       /* Largura dos códigos: 12 (offset 4) */
    uint8_t strategy;        /* Estratégia de dicionário cheio: 0=Freeze (offset 5) */
    uint16_t reserved;       /* Reservado: 0 (offset 6..7) */
    uint64_t original_size;  /* Tamanho original em bytes (offset 8..15) */
} LzwHeader;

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

/* Verifica se dois caminhos referenciam o mesmo arquivo físico (evita truncar a própria entrada) */
static inline bool lzw_paths_are_same(const char *path_a, const char *path_b) {
    if (!path_a || !path_b) return false;
    if (strcmp(path_a, path_b) == 0) return true;

#if defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__))
    struct stat st_a;
    struct stat st_b;
    if (stat(path_a, &st_a) == 0 && stat(path_b, &st_b) == 0) {
        if (st_a.st_dev == st_b.st_dev && st_a.st_ino == st_b.st_ino) {
            return true;
        }
    }
#elif defined(_WIN32)
    char resolved_a[_MAX_PATH];
    char resolved_b[_MAX_PATH];
    if (_fullpath(resolved_a, path_a, _MAX_PATH) != NULL &&
        _fullpath(resolved_b, path_b, _MAX_PATH) != NULL) {
        if (_stricmp(resolved_a, resolved_b) == 0) {
            return true;
        }
    }
#endif

    return false;
}

/* Obtém o tamanho de um arquivo em 64 bits e reposiciona o cursor no início */
static inline bool lzw_get_file_size(FILE *fp, uint64_t *out_size) {
    if (!fp || !out_size) return false;

#if defined(_WIN32)
    if (_fseeki64(fp, 0, SEEK_END) != 0) return false;
    __int64 pos = _ftelli64(fp);
    if (pos < 0) return false;
    if (_fseeki64(fp, 0, SEEK_SET) != 0) return false;
    *out_size = (uint64_t)pos;
    return true;
#elif defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__))
    if (fseeko(fp, 0, SEEK_END) != 0) return false;
    off_t pos = ftello(fp);
    if (pos < 0) return false;
    if (fseeko(fp, 0, SEEK_SET) != 0) return false;
    *out_size = (uint64_t)pos;
    return true;
#else
    if (fseek(fp, 0, SEEK_END) != 0) return false;
    long pos = ftell(fp);
    if (pos < 0) return false;
    if (fseek(fp, 0, SEEK_SET) != 0) return false;
    *out_size = (uint64_t)pos;
    return true;
#endif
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

