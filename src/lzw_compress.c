#include "lzw_compress.h"
#include "bitio.h"
#include "lzw_hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Helper para formatar representação legível de bytes/strings no modo debug */
static void format_debug_byte(uint8_t b, char *buf, size_t buf_size) {
    if (isprint(b) && b != '\\' && b != '\"' && b != '\'') {
        snprintf(buf, buf_size, "'%c'", b);
    } else {
        snprintf(buf, buf_size, "'\\x%02X'", b);
    }
}

static void format_debug_string(const uint8_t *bytes, size_t len, char *buf, size_t buf_size) {
    size_t pos = 0;
    if (pos < buf_size) buf[pos++] = '\"';
    for (size_t i = 0; i < len && pos + 5 < buf_size; i++) {
        uint8_t b = bytes[i];
        if (isprint(b) && b != '\"' && b != '\\') {
            buf[pos++] = (char)b;
        } else if (b == '\n') {
            buf[pos++] = '\\'; buf[pos++] = 'n';
        } else if (b == '\t') {
            buf[pos++] = '\\'; buf[pos++] = 't';
        } else if (b == '\r') {
            buf[pos++] = '\\'; buf[pos++] = 'r';
        } else {
            pos += snprintf(&buf[pos], buf_size - pos, "\\x%02X", b);
        }
    }
    if (pos < buf_size) buf[pos++] = '\"';
    if (pos < buf_size) buf[pos] = '\0';
    else buf[buf_size - 1] = '\0';
}

/* Estrutura auxiliar de debug para reconstruir strings das entradas */
typedef struct {
    uint16_t prefix[LZW_MAX_CODES];
    uint8_t suffix[LZW_MAX_CODES];
} DebugDict;

static size_t reconstruct_string(const DebugDict *dd, uint16_t code, uint8_t *out) {
    uint8_t tmp[LZW_MAX_CODES];
    size_t len = 0;
    uint16_t c = code;
    while (c != LZW_INVALID_CODE && len < LZW_MAX_CODES) {
        if (c < LZW_ROOT_CODES) {
            tmp[len++] = (uint8_t)c;
            break;
        }
        tmp[len++] = dd->suffix[c];
        c = dd->prefix[c];
    }
    for (size_t i = 0; i < len; i++) {
        out[i] = tmp[len - 1 - i];
    }
    return len;
}

bool lzw_compress_file(const char *input_path, const char *output_path, bool debug) {
    if (!input_path || !output_path) {
        fprintf(stderr, "Erro: Caminhos de entrada ou saida invalidos.\n");
        return false;
    }

    FILE *in = fopen(input_path, "rb");
    if (!in) {
        fprintf(stderr, "Erro: Nao foi possivel abrir o arquivo de entrada: %s\n", input_path);
        return false;
    }

    /* Determina o tamanho do arquivo original */
    if (fseek(in, 0, SEEK_END) != 0) {
        fprintf(stderr, "Erro ao determinar tamanho do arquivo de entrada.\n");
        fclose(in);
        return false;
    }
    long file_size_long = ftell(in);
    if (file_size_long < 0) {
        fprintf(stderr, "Erro ao obter tamanho do arquivo de entrada.\n");
        fclose(in);
        return false;
    }
    uint64_t original_size = (uint64_t)file_size_long;
    rewind(in);

    FILE *out = fopen(output_path, "wb");
    if (!out) {
        fprintf(stderr, "Erro: Nao foi possivel criar o arquivo de saida: %s\n", output_path);
        fclose(in);
        return false;
    }

    /* Escreve o cabeçalho binário (16 bytes) */
    LzwHeader header;
    memcpy(header.magic, LZW_MAGIC, LZW_MAGIC_LEN);
    header.bit_width = LZW_DEFAULT_BITS;
    header.strategy = LZW_STRATEGY_FREEZE;
    header.reserved = 0;
    header.original_size = original_size;

    if (fwrite(&header, sizeof(LzwHeader), 1, out) != 1) {
        fprintf(stderr, "Erro ao gravar cabecalho no arquivo comprimido.\n");
        fclose(in);
        fclose(out);
        return false;
    }

    /* Caso de borda: arquivo vazio */
    if (original_size == 0) {
        if (debug) {
            printf("[DEBUG] Arquivo de entrada vazio (0 bytes). Cabecalho gravado com sucesso.\n");
        }
        fclose(in);
        fclose(out);
        return true;
    }

    /* Inicializa estruturas de dados */
    LzwHashTable *ht = (LzwHashTable *)malloc(sizeof(LzwHashTable));
    if (!ht) {
        fprintf(stderr, "Erro: Memoria insuficiente para tabela hash.\n");
        fclose(in);
        fclose(out);
        return false;
    }
    lzw_hash_init(ht);

    BitWriter bw;
    bit_writer_init(&bw, out);

    DebugDict *dd = NULL;
    if (debug) {
        dd = (DebugDict *)malloc(sizeof(DebugDict));
        if (dd) {
            for (uint32_t i = 0; i < LZW_ROOT_CODES; i++) {
                dd->prefix[i] = LZW_INVALID_CODE;
                dd->suffix[i] = (uint8_t)i;
            }
            printf("%-8s %-16s %-8s %s\n", "passo", "string", "emite", "nova entrada");
        }
    }

    uint16_t next_code = LZW_FIRST_DICT_CODE;
    uint64_t step = 0;

    int first_byte = fgetc(in);
    if (first_byte == EOF) {
        /* Inesperado com original_size > 0 */
        free(ht);
        if (dd) free(dd);
        fclose(in);
        fclose(out);
        return false;
    }

    uint16_t prefix = (uint16_t)first_byte;
    int c;

    while ((c = fgetc(in)) != EOF) {
        uint8_t suffix = (uint8_t)c;
        uint16_t found_code = 0;

        if (lzw_hash_find(ht, prefix, suffix, &found_code)) {
            prefix = found_code;
        } else {
            step++;
            /* Emite o código do prefixo */
            if (!bit_writer_write(&bw, prefix, LZW_DEFAULT_BITS)) {
                fprintf(stderr, "Erro ao escrever bits no arquivo comprimido.\n");
                free(ht);
                if (dd) free(dd);
                fclose(in);
                fclose(out);
                return false;
            }

            /* Trata nova entrada no dicionário */
            if (next_code < LZW_MAX_CODES) {
                lzw_hash_insert(ht, prefix, suffix, next_code);

                if (debug && dd) {
                    dd->prefix[next_code] = prefix;
                    dd->suffix[next_code] = suffix;

                    uint8_t str_prefix[LZW_MAX_CODES];
                    size_t len_prefix = reconstruct_string(dd, prefix, str_prefix);
                    char str_prefix_fmt[64];
                    format_debug_string(str_prefix, len_prefix, str_prefix_fmt, sizeof(str_prefix_fmt));

                    uint8_t str_entry[LZW_MAX_CODES];
                    size_t len_entry = reconstruct_string(dd, next_code, str_entry);
                    char str_entry_fmt[64];
                    format_debug_string(str_entry, len_entry, str_entry_fmt, sizeof(str_entry_fmt));

                    char char_fmt[16];
                    format_debug_byte(suffix, char_fmt, sizeof(char_fmt));

                    printf("%-8llu %-16s %-8u %u = (%u, %s) %s\n",
                           (unsigned long long)step,
                           str_prefix_fmt,
                           prefix,
                           next_code,
                           prefix,
                           char_fmt,
                           str_entry_fmt);
                }

                next_code++;
                if (next_code == LZW_MAX_CODES) {
                    if (debug) {
                        printf("[DEBUG] Dicionario atingiu capacidade maxima (%u entradas). Estrategia ativada: CONGELAMENTO.\n",
                               LZW_MAX_CODES);
                    }
                }
            } else {
                /* Dicionário cheio / congelado */
                if (debug && dd) {
                    uint8_t str_prefix[LZW_MAX_CODES];
                    size_t len_prefix = reconstruct_string(dd, prefix, str_prefix);
                    char str_prefix_fmt[64];
                    format_debug_string(str_prefix, len_prefix, str_prefix_fmt, sizeof(str_prefix_fmt));

                    printf("%-8llu %-16s %-8u -\n",
                           (unsigned long long)step,
                           str_prefix_fmt,
                           prefix);
                }
            }

            prefix = (uint16_t)suffix;
        }
    }

    /* Emite o último prefixo restante */
    step++;
    if (!bit_writer_write(&bw, prefix, LZW_DEFAULT_BITS)) {
        fprintf(stderr, "Erro ao escrever bits finais.\n");
        free(ht);
        if (dd) free(dd);
        fclose(in);
        fclose(out);
        return false;
    }

    if (debug && dd) {
        uint8_t str_prefix[LZW_MAX_CODES];
        size_t len_prefix = reconstruct_string(dd, prefix, str_prefix);
        char str_prefix_fmt[64];
        format_debug_string(str_prefix, len_prefix, str_prefix_fmt, sizeof(str_prefix_fmt));

        printf("%-8llu %-16s %-8u -\n",
               (unsigned long long)step,
               str_prefix_fmt,
               prefix);
    }

    /* Descarrega quaisquer bits restantes preenchendo com zeros */
    if (!bit_writer_flush(&bw)) {
        fprintf(stderr, "Erro no flush final de bits.\n");
        free(ht);
        if (dd) free(dd);
        fclose(in);
        fclose(out);
        return false;
    }

    free(ht);
    if (dd) free(dd);
    fclose(in);
    fclose(out);
    return true;
}
