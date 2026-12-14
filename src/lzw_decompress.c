#include "lzw_decompress.h"
#include "bitio.h"
#include "lzw_debug.h"
#include "lzw_dict.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool lzw_decompress_file(const char *input_path, const char *output_path, bool debug) {
    if (!input_path || !output_path || input_path[0] == '\0' || output_path[0] == '\0') {
        fprintf(stderr, "Erro: Caminhos de entrada ou saida invalidos.\n");
        return false;
    }

    if (lzw_paths_are_same(input_path, output_path)) {
        fprintf(stderr, "Erro: O arquivo de entrada e de saida apontam para o mesmo arquivo.\n");
        return false;
    }

    FILE *in = fopen(input_path, "rb");
    if (!in) {
        fprintf(stderr, "Erro: Nao foi possivel abrir o arquivo comprimido: %s\n", input_path);
        return false;
    }
    setvbuf(in, NULL, _IOFBF, LZW_IO_BUFFER_SIZE);

    /* Leitura e validação rigorosa do cabeçalho (16 bytes little-endian) */
    LzwHeader header;
    if (!lzw_header_read(in, &header)) {
        fprintf(stderr, "Erro: Arquivo comprimido malformado (cabecalho incompleto ou inexistente).\n");
        fclose(in);
        return false;
    }

    if (memcmp(header.magic, LZW_MAGIC, LZW_MAGIC_LEN) != 0) {
        fprintf(stderr, "Erro: Formato de arquivo desconhecido ou numero magico invalido.\n");
        fclose(in);
        return false;
    }

    if (header.bit_width != LZW_DEFAULT_BITS) {
        fprintf(stderr, "Erro: Largura de bits (%u) nao suportada nesta versao.\n", header.bit_width);
        fclose(in);
        return false;
    }

    if (header.strategy != LZW_STRATEGY_FREEZE) {
        fprintf(stderr, "Erro: Estrategia de dicionario (%u) nao suportada ou arquivo corrompido.\n",
                header.strategy);
        fclose(in);
        return false;
    }

    if (header.reserved != 0) {
        fprintf(stderr, "Erro: Cabecalho malformado (campo reservado invalido).\n");
        fclose(in);
        return false;
    }

    FILE *out = fopen(output_path, "wb");
    if (!out) {
        fprintf(stderr, "Erro: Nao foi possivel criar o arquivo de saida: %s\n", output_path);
        fclose(in);
        return false;
    }
    setvbuf(out, NULL, _IOFBF, LZW_IO_BUFFER_SIZE);

    /* Caso de borda: arquivo original era vazio */
    if (header.original_size == 0) {
        if (fgetc(in) != EOF) {
            fprintf(stderr, "Erro: Arquivo comprimido malformado (dados excedentes para arquivo vazio).\n");
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }
        if (ferror(in)) {
            fprintf(stderr, "Erro de leitura ao validar arquivo comprimido.\n");
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }
        if (debug) {
            printf("[DEBUG] Arquivo original vazio (0 bytes). Descompressao concluida imediatamente.\n");
        }
        fclose(in);
        if (fclose(out) != 0) {
            fprintf(stderr, "Erro ao finalizar escrita no arquivo descompactado.\n");
            remove(output_path);
            return false;
        }
        return true;
    }

    /* Inicializa o dicionário com as 256 raízes */
    LzwDict dict;
    lzw_dict_init(&dict);

    BitReader br;
    bit_reader_init(&br, in);

    uint64_t remaining_bytes = header.original_size;
    uint64_t step = 0;

    if (debug) {
        printf("%-8s %-8s %-16s %s\n", "passo", "lido", "string", "nova entrada");
    }

    /* Lê o primeiro código */
    uint32_t first_code = 0;
    if (!bit_reader_read(&br, LZW_DEFAULT_BITS, &first_code)) {
        fprintf(stderr, "Erro: Arquivo comprimido malformado (falha ao ler primeiro codigo).\n");
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }

    if (first_code >= LZW_ROOT_CODES) {
        fprintf(stderr, "Erro: Primeiro codigo LZW invalido (%u).\n", first_code);
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }

    uint8_t first_byte = (uint8_t)first_code;
    if (fputc(first_byte, out) == EOF) {
        fprintf(stderr, "Erro de escrita no arquivo descompactado.\n");
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }
    remaining_bytes--;
    step++;

    if (debug) {
        char str_fmt[16];
        lzw_debug_format_string(&first_byte, 1, str_fmt, sizeof(str_fmt));
        printf("%-8llu %-8u %-16s -\n", (unsigned long long)step, first_code, str_fmt);
    }

    uint16_t old_code = (uint16_t)first_code;
    uint8_t seq_buffer[LZW_MAX_CODES];

    while (remaining_bytes > 0) {
        uint32_t new_code = 0;
        if (!bit_reader_read(&br, LZW_DEFAULT_BITS, &new_code)) {
            fprintf(stderr, "Erro: Fim de arquivo inesperado no arquivo comprimido (%llu bytes restantes).\n",
                    (unsigned long long)remaining_bytes);
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }

        size_t seq_len = 0;
        uint8_t char_k = 0;

        if (new_code < dict.size) {
            /* Código já presente no dicionário */
            seq_len = lzw_dict_decode_string(&dict, (uint16_t)new_code, seq_buffer, sizeof(seq_buffer));
            if (seq_len == 0) {
                fprintf(stderr, "Erro interno ao decodificar codigo %u.\n", new_code);
                fclose(in);
                fclose(out);
                remove(output_path);
                return false;
            }
            char_k = seq_buffer[0];
        } else if (new_code == dict.size) {
            /* Caso especial KwKwK: obtém o primeiro caractere de old_code em O(1) */
            char_k = lzw_dict_get_first_char(&dict, old_code);
            seq_len = lzw_dict_decode_string(&dict, old_code, seq_buffer, sizeof(seq_buffer) - 1);
            if (seq_len == 0) {
                fprintf(stderr, "Erro interno ao tratar caso KwKwK para codigo %u.\n", old_code);
                fclose(in);
                fclose(out);
                remove(output_path);
                return false;
            }
            seq_buffer[seq_len++] = char_k;
        } else {
            /* Código inexistente e maior que dict.size: arquivo corrompido */
            fprintf(stderr, "Erro: Arquivo comprimido malformado (codigo lido %u excede tamanho do dicionario %u).\n",
                    new_code, dict.size);
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }

        /* Valida consistência com o tamanho original declarado antes de gravar */
        if ((uint64_t)seq_len > remaining_bytes) {
            fprintf(stderr, "Erro: Arquivo comprimido malformado (dados decodificados excedem tamanho original).\n");
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }

        if (fwrite(seq_buffer, 1, seq_len, out) != seq_len) {
            fprintf(stderr, "Erro ao escrever dados descomprimidos.\n");
            fclose(in);
            fclose(out);
            remove(output_path);
            return false;
        }
        remaining_bytes -= seq_len;
        step++;

        /* Adiciona nova entrada no dicionário */
        uint16_t added_code = 0;
        bool added = lzw_dict_add(&dict, old_code, char_k, &added_code);

        if (debug) {
            char str_seq_fmt[64];
            lzw_debug_format_string(seq_buffer, seq_len, str_seq_fmt, sizeof(str_seq_fmt));

            if (added) {
                uint8_t entry_buf[LZW_MAX_CODES];
                size_t entry_len = lzw_dict_decode_string(&dict, added_code, entry_buf, sizeof(entry_buf));
                char entry_fmt[64];
                lzw_debug_format_string(entry_buf, entry_len, entry_fmt, sizeof(entry_fmt));

                char char_k_fmt[16];
                lzw_debug_format_byte(char_k, char_k_fmt, sizeof(char_k_fmt));

                printf("%-8llu %-8u %-16s %u = (%u, %s) %s\n",
                       (unsigned long long)step,
                       new_code,
                       str_seq_fmt,
                       added_code,
                       old_code,
                       char_k_fmt,
                       entry_fmt);

                if (dict.size == LZW_MAX_CODES) {
                    printf("[DEBUG] Dicionario atingiu capacidade maxima (%u entradas). Estrategia ativada: CONGELAMENTO.\n",
                           LZW_MAX_CODES);
                }
            } else {
                printf("%-8llu %-8u %-16s -\n",
                       (unsigned long long)step,
                       new_code,
                       str_seq_fmt);
            }
        }

        old_code = (uint16_t)new_code;
    }

    /* Valida bits residuais de padding e ausência de bytes extras após o fim do fluxo */
    if (!bit_reader_validate_padding(&br)) {
        fprintf(stderr, "Erro: Arquivo comprimido malformado (bits de padding invalidos no ultimo byte).\n");
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }

    if (fgetc(in) != EOF) {
        fprintf(stderr, "Erro: Arquivo comprimido malformado (dados excedentes apos o fim do fluxo).\n");
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }

    if (ferror(in)) {
        fprintf(stderr, "Erro de leitura ao verificar termino do arquivo comprimido.\n");
        fclose(in);
        fclose(out);
        remove(output_path);
        return false;
    }

    fclose(in);
    if (fclose(out) != 0) {
        fprintf(stderr, "Erro ao fechar o arquivo descompactado.\n");
        remove(output_path);
        return false;
    }
    return true;
}

