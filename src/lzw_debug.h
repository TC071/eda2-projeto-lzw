#ifndef LZW_DEBUG_H
#define LZW_DEBUG_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Formata um byte para exibição legível no modo --debug (ex: 'A' ou '\x0A').
 */
void lzw_debug_format_byte(uint8_t b, char *buf, size_t buf_size);

/**
 * Formata uma sequência de bytes como string legível com escapes para --debug.
 */
void lzw_debug_format_string(const uint8_t *bytes, size_t len, char *buf, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif /* LZW_DEBUG_H */
