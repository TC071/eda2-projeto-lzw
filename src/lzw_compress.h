#ifndef LZW_COMPRESS_H
#define LZW_COMPRESS_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Executa a compressão LZW do arquivo de entrada para o arquivo de saída.
 * Retorna true em sucesso, false em caso de erro.
 */
bool lzw_compress_file(const char *input_path, const char *output_path, bool debug);

#ifdef __cplusplus
}
#endif

#endif /* LZW_COMPRESS_H */

