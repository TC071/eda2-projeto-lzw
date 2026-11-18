#include "lzw_hash.h"
#include <string.h>

static inline uint32_t make_key(uint16_t prefix, uint8_t suffix) {
    return (((uint32_t)prefix) << 8) | (uint32_t)suffix;
}

static inline uint32_t hash_function(uint32_t key) {
    /* Multiplicador de Knuth (Fibonacci hashing) para excelente dispersão de inteiros */
    return (uint32_t)(((uint64_t)key * 2654435761ULL) % LZW_HASH_SIZE);
}

void lzw_hash_init(LzwHashTable *ht) {
    if (!ht) return;
    lzw_hash_reset(ht);
}

void lzw_hash_reset(LzwHashTable *ht) {
    if (!ht) return;
    for (size_t i = 0; i < LZW_HASH_SIZE; i++) {
        ht->entries[i].key = LZW_HASH_EMPTY_KEY;
        ht->entries[i].code = 0;
        ht->entries[i].pad = 0;
    }
    ht->count = 0;
}

bool lzw_hash_find(const LzwHashTable *ht, uint16_t prefix, uint8_t suffix, uint16_t *out_code) {
    if (!ht) return false;

    uint32_t target_key = make_key(prefix, suffix);
    uint32_t idx = hash_function(target_key);

    for (size_t i = 0; i < LZW_HASH_SIZE; i++) {
        uint32_t cur_key = ht->entries[idx].key;
        if (cur_key == target_key) {
            if (out_code) {
                *out_code = ht->entries[idx].code;
            }
            return true;
        }
        if (cur_key == LZW_HASH_EMPTY_KEY) {
            return false; /* Não encontrado */
        }
        idx++;
        if (idx >= LZW_HASH_SIZE) {
            idx = 0;
        }
    }
    return false;
}

bool lzw_hash_insert(LzwHashTable *ht, uint16_t prefix, uint8_t suffix, uint16_t code) {
    if (!ht) return false;

    uint32_t target_key = make_key(prefix, suffix);
    uint32_t idx = hash_function(target_key);

    for (size_t i = 0; i < LZW_HASH_SIZE; i++) {
        uint32_t cur_key = ht->entries[idx].key;
        if (cur_key == target_key) {
            /* Já existe, atualiza código */
            ht->entries[idx].code = code;
            return true;
        }
        if (cur_key == LZW_HASH_EMPTY_KEY) {
            ht->entries[idx].key = target_key;
            ht->entries[idx].code = code;
            ht->count++;
            return true;
        }
        idx++;
        if (idx >= LZW_HASH_SIZE) {
            idx = 0;
        }
    }
    return false; /* Tabela cheia */
}

