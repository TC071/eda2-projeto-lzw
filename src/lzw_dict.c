#include "lzw_dict.h"
#include <string.h>

void lzw_dict_init(LzwDict *dict) {
    if (!dict) return;
    lzw_dict_reset(dict);
}

void lzw_dict_reset(LzwDict *dict) {
    if (!dict) return;
    for (uint32_t i = 0; i < LZW_ROOT_CODES; i++) {
        dict->entries[i].prefix = LZW_INVALID_CODE;
        dict->entries[i].suffix = (uint8_t)i;
        dict->entries[i].first_char = (uint8_t)i;
    }
    dict->size = LZW_ROOT_CODES;
}

bool lzw_dict_add(LzwDict *dict, uint16_t prefix, uint8_t suffix, uint16_t *out_code) {
    if (!dict || dict->size >= LZW_MAX_CODES) {
        return false;
    }

    uint16_t new_code = dict->size;
    dict->entries[new_code].prefix = prefix;
    dict->entries[new_code].suffix = suffix;

    /* O primeiro caractere de (prefix + suffix) é o primeiro caractere de prefix */
    if (prefix < dict->size) {
        dict->entries[new_code].first_char = dict->entries[prefix].first_char;
    } else {
        dict->entries[new_code].first_char = suffix;
    }

    if (out_code) {
        *out_code = new_code;
    }
    dict->size++;
    return true;
}

uint8_t lzw_dict_get_first_char(const LzwDict *dict, uint16_t code) {
    if (!dict || code >= dict->size) {
        return 0;
    }
    return dict->entries[code].first_char;
}

size_t lzw_dict_decode_string(const LzwDict *dict, uint16_t code, uint8_t *out_buffer, size_t max_len) {
    if (!dict || code >= dict->size || !out_buffer || max_len == 0) {
        return 0;
    }

    /* Pilha reversa temporária */
    uint8_t stack[LZW_MAX_CODES];
    size_t stack_len = 0;
    uint16_t curr = code;

    while (curr != LZW_INVALID_CODE && curr < dict->size && stack_len < LZW_MAX_CODES) {
        stack[stack_len++] = dict->entries[curr].suffix;
        curr = dict->entries[curr].prefix;
    }

    if (stack_len > max_len) {
        stack_len = max_len;
    }

    /* Descarrega a pilha na ordem direta */
    for (size_t i = 0; i < stack_len; i++) {
        out_buffer[i] = stack[stack_len - 1 - i];
    }

    return stack_len;
}

