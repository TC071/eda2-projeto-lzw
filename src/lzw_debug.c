#include "lzw_debug.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

void lzw_debug_format_byte(uint8_t b, char *buf, size_t buf_size) {
    if (!buf || buf_size == 0) return;

    if (b == '\n') {
        snprintf(buf, buf_size, "'\\n'");
    } else if (b == '\t') {
        snprintf(buf, buf_size, "'\\t'");
    } else if (b == '\r') {
        snprintf(buf, buf_size, "'\\r'");
    } else if (isprint(b) && b != '\\' && b != '\"' && b != '\'') {
        snprintf(buf, buf_size, "'%c'", b);
    } else {
        snprintf(buf, buf_size, "'\\x%02X'", b);
    }
}

void lzw_debug_format_string(const uint8_t *bytes, size_t len, char *buf, size_t buf_size) {
    if (!buf || buf_size == 0) return;
    if (!bytes && len > 0) len = 0;

    if (buf_size < 6) {
        snprintf(buf, buf_size, "\"\"");
        return;
    }

    size_t pos = 0;
    buf[pos++] = '\"';

    size_t i = 0;
    for (; i < len; i++) {
        uint8_t b = bytes[i];
        char token[5];
        size_t tlen = 0;

        if (isprint(b) && b != '\"' && b != '\\') {
            token[0] = (char)b;
            tlen = 1;
        } else if (b == '\n') {
            token[0] = '\\';
            token[1] = 'n';
            tlen = 2;
        } else if (b == '\t') {
            token[0] = '\\';
            token[1] = 't';
            tlen = 2;
        } else if (b == '\r') {
            token[0] = '\\';
            token[1] = 'r';
            tlen = 2;
        } else {
            snprintf(token, sizeof(token), "\\x%02X", b);
            tlen = 4;
        }

        /* Reserva 2 bytes (" + \0) para o último caractere, ou 5 bytes (..." + \0) caso trunque adiante */
        size_t tail_needed = (i + 1 == len) ? 2U : 5U;
        if (pos + tlen + tail_needed > buf_size) {
            break;
        }

        memcpy(&buf[pos], token, tlen);
        pos += tlen;
    }

    if (i < len) {
        buf[pos++] = '.';
        buf[pos++] = '.';
        buf[pos++] = '.';
    }
    buf[pos++] = '\"';
    buf[pos] = '\0';
}
