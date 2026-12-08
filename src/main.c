#include "common.h"
#include "lzw_compress.h"
#include "lzw_decompress.h"
#include <stdio.h>
#include <string.h>

static void print_usage(const char *prog_name) {
    fprintf(stderr, "Uso: %s [--debug] <MODO> <arquivo_entrada> <arquivo_saida>\n", prog_name);
    fprintf(stderr, "Modos disponiveis:\n");
    fprintf(stderr, "  --com, -c, --c    Executa a compressao de arquivo_entrada para arquivo_saida\n");
    fprintf(stderr, "  --desc, -d, --d   Executa a descompressao de arquivo_entrada para arquivo_saida\n");
    fprintf(stderr, "Opcoes:\n");
    fprintf(stderr, "  --debug           Imprime o rastro passo a passo na saida padrao (stdout)\n");
}

static bool parse_mode(const char *mode_str, LzwMode *out_mode) {
    if (!mode_str || !out_mode) return false;

    if (strcmp(mode_str, "--com") == 0 ||
        strcmp(mode_str, "-c") == 0 ||
        strcmp(mode_str, "--c") == 0) {
        *out_mode = LZW_MODE_COMPRESS;
        return true;
    }

    if (strcmp(mode_str, "--desc") == 0 ||
        strcmp(mode_str, "-d") == 0 ||
        strcmp(mode_str, "--d") == 0) {
        *out_mode = LZW_MODE_DECOMPRESS;
        return true;
    }

    return false;
}

static bool parse_args(int argc, char *argv[], LzwConfig *cfg) {
    if (!cfg || argc < 4 || argc > 5) {
        return false;
    }

    cfg->debug = false;
    cfg->mode = LZW_MODE_NONE;
    int arg_idx = 1;

    /* A flag opcional --debug DEVE preceder o modo */
    if (strcmp(argv[arg_idx], "--debug") == 0) {
        cfg->debug = true;
        arg_idx++;
        if (argc != 5) {
            fprintf(stderr, "Erro: Quantidade invalida de argumentos para modo debug.\n");
            return false;
        }
    } else if (argc != 4) {
        fprintf(stderr, "Erro: Quantidade invalida de argumentos.\n");
        return false;
    }

    const char *mode_str = argv[arg_idx++];
    if (!parse_mode(mode_str, &cfg->mode)) {
        fprintf(stderr, "Erro: Modo invalido '%s'. Use '--com' (-c/--c) ou '--desc' (-d/--d).\n",
                mode_str);
        return false;
    }

    cfg->input_path = argv[arg_idx++];
    cfg->output_path = argv[arg_idx++];
    if (!cfg->input_path || cfg->input_path[0] == '\0' ||
        !cfg->output_path || cfg->output_path[0] == '\0') {
        fprintf(stderr, "Erro: Caminhos de entrada e saida nao podem ser vazios.\n");
        return false;
    }

    return true;
}

int main(int argc, char *argv[]) {
    LzwConfig cfg;
    if (!parse_args(argc, argv, &cfg)) {
        print_usage(argv[0]);
        return 1;
    }

    bool success = false;
    if (cfg.mode == LZW_MODE_COMPRESS) {
        success = lzw_compress_file(cfg.input_path, cfg.output_path, cfg.debug);
    } else if (cfg.mode == LZW_MODE_DECOMPRESS) {
        success = lzw_decompress_file(cfg.input_path, cfg.output_path, cfg.debug);
    }

    if (!success) {
        /* Mensagens especificas de erro ja foram impressas no stderr */
        return 1;
    }

    return 0;
}
