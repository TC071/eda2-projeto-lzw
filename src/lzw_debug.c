#include "lzw_debug.h"
#include <ctype.h>
#include <stdio.h>

void lzw_debug_format_byte(uint8_t b, char *buf, size_t buf_size) {
    if (!buf || buf_size == 0) return;

    if (isprint(b) && b != '\\' && b != '\"' && b != '\'') {
        snprintf(buf, buf_size, "'%c'", b);
    } else {
        snprintf(buf, buf_size, "'\\x%02X'", b);
    }
}

void lzw_debug_format_string(const uint8_t *bytes, size_t len, char *buf, size_t buf_size) {
    if (!buf || buf_size == 0) return;

    size_t pos = 0;
    if (pos + 1 < buf_size) {
        buf[pos++] = '\"';
    }

    for (size_t i = 0; i < len && pos + 6 < buf_size; i++) {
        uint8_t b = bytes[i];
        if (isprint(b) && b != '\"' && b != '\\') {
            buf[pos++] = (char)b;
        } else if (b == '\n') {
            buf[pos++] = '\\';
            buf[pos++] = 'n';
        } else if (b == '\t') {
            buf[pos++] = '\\';
            buf[pos++] = 't';
        } else if (b == '\r') {
            buf[pos++] = '\\';
            buf[pos++] = 'r';
        } else {
            int written = snprintf(&buf[pos], buf_size - pos, "\\x%02X", b);
            if (written < 0 || (size_t)written >= buf_size - pos) {
                pos = buf_size - 2;
                break;
            }
            pos += (size_t)written;
        }
    }

    if (pos + 1 < buf_size) {
        buf[pos++] = '\"';
    }
    buf[pos < buf_size ? pos : buf_size - 1] = '\0';
}
