#ifndef LZW_DICT_H
#define LZW_DICT_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Entrada do dicionário do decodificador (armazenada em vetor indexado diretamente pelo código) */
typedef struct {
    uint16_t prefix;    /* Código anterior ou LZW_INVALID_CODE */
    uint8_t suffix;     /* Caractere sufixo */
    uint8_t first_char; /* Primeiro caractere da sequência completa (cache O(1)) */
} LzwDictEntry;

/* Dicionário de descompressão */
typedef struct {
    LzwDictEntry entries[LZW_MAX_CODES];
    uint16_t size; /* Quantidade de entradas ativas (inicia em 256) */
} LzwDict;

/* Inicializa o dicionário populando os códigos raízes (0..255) */
void lzw_dict_init(LzwDict *dict);

/* Reinicia o dicionário para o estado inicial com apenas as 256 raízes */
void lzw_dict_reset(LzwDict *dict);

/*
 * Adiciona uma nova entrada no dicionário.
 * Retorna true se adicionado com sucesso e preenche *out_code.
 * Retorna false se o dicionário estiver cheio (size >= LZW_MAX_CODES).
 */
bool lzw_dict_add(LzwDict *dict, uint16_t prefix, uint8_t suffix, uint16_t *out_code);

/*
 * Obtém em O(1) o primeiro caractere da sequência representada por 'code'.
 */
uint8_t lzw_dict_get_first_char(const LzwDict *dict, uint16_t code);

/*
 * Reconstrói a string representada por 'code' preenchendo out_buffer na ordem original.
 * Retorna a quantidade de bytes gravados em out_buffer.
 */
size_t lzw_dict_decode_string(const LzwDict *dict, uint16_t code, uint8_t *out_buffer, size_t max_len);

#ifdef __cplusplus
}
#endif

#endif /* LZW_DICT_H */

