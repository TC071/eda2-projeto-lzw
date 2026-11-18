#include "common.h"
#include "lzw_compress.h"
#include "lzw_decompress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog_name) {
    fprintf(stderr, "Uso: %s [--debug] <MODO> <arquivo_entrada> <arquivo_saida>\n", prog_name);
    fprintf(stderr, "Modos disponiveis:\n");
    fprintf(stderr, "  --com   Executa a compressao de arquivo_entrada para arquivo_saida\n");
    fprintf(stderr, "  --desc  Executa a descompressao de arquivo_entrada para arquivo_saida\n");
    fprintf(stderr, "Opcoes:\n");
    fprintf(stderr, "  --debug Imprime o rastro passo a passo na saida padrao (stdout)\n");
}

int main(int argc, char *argv[]) {
    if (argc < 4 || argc > 5) {
        print_usage(argv[0]);
        return 1;
    }

    bool debug = false;
    int arg_idx = 1;

    /* A flag opcional --debug DEVE preceder o modo */
    if (strcmp(argv[arg_idx], "--debug") == 0) {
        debug = true;
        arg_idx++;
        if (argc != 5) {
            fprintf(stderr, "Erro: Quantidade invalida de argumentos para modo debug.\n");
            print_usage(argv[0]);
            return 1;
        }
    } else {
        if (argc != 4) {
            fprintf(stderr, "Erro: Quantidade invalida de argumentos.\n");
            print_usage(argv[0]);
            return 1;
        }
    }

    const char *mode_str = argv[arg_idx++];
    const char *input_path = argv[arg_idx++];
    const char *output_path = argv[arg_idx++];

    LzwMode mode = LZW_MODE_NONE;
    if (strcmp(mode_str, "--com") == 0) {
        mode = LZW_MODE_COMPRESS;
    } else if (strcmp(mode_str, "--desc") == 0) {
        mode = LZW_MODE_DECOMPRESS;
    } else {
        fprintf(stderr, "Erro: Modo invalido '%s'. Use '--com' ou '--desc'.\n", mode_str);
        print_usage(argv[0]);
        return 1;
    }

    bool success = false;
    if (mode == LZW_MODE_COMPRESS) {
        success = lzw_compress_file(input_path, output_path, debug);
    } else if (mode == LZW_MODE_DECOMPRESS) {
        success = lzw_decompress_file(input_path, output_path, debug);
    }

    if (!success) {
        /* Mensagens específicas de erro já foram impressas no stderr */
        return 1;
    }

    return 0;
}

