#ifndef LZW_HASH_H
#define LZW_HASH_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Tamanho primo da tabela hash para fator de carga < 0.25 com 4096 códigos */
#define LZW_HASH_SIZE 16381
#define LZW_HASH_EMPTY_KEY 0xFFFFFFFFU

/* Entrada individual da tabela hash (8 bytes) */
typedef struct {
    uint32_t key;   /* Chave combinada: (prefix << 8) | suffix */
    uint16_t code;  /* Código associado à sequência */
    uint16_t pad;   /* Alinhamento */
} LzwHashEntry;

/* Tabela Hash para busca O(1) no codificador LZW */
typedef struct {
    LzwHashEntry entries[LZW_HASH_SIZE];
    size_t count;
} LzwHashTable;

/* Inicializa a tabela hash */
void lzw_hash_init(LzwHashTable *ht);

/* Limpa todas as entradas da tabela hash */
void lzw_hash_reset(LzwHashTable *ht);

/*
 * Busca o par (prefix, suffix) na tabela.
 * Retorna true se encontrado (e preenche *out_code), ou false caso contrário.
 */
bool lzw_hash_find(const LzwHashTable *ht, uint16_t prefix, uint8_t suffix, uint16_t *out_code);

/*
 * Insere o par (prefix, suffix) associado a 'code'.
 * Retorna true em caso de sucesso, false se tabela cheia.
 */
bool lzw_hash_insert(LzwHashTable *ht, uint16_t prefix, uint8_t suffix, uint16_t code);

#ifdef __cplusplus
}
#endif

#endif /* LZW_HASH_H */

