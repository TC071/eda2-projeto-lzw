#ifndef LZW_DECOMPRESS_H
#define LZW_DECOMPRESS_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Executa a descompressão LZW do arquivo de entrada para o arquivo de saída.
 * Retorna true em sucesso, false em caso de arquivo malformado ou erro de E/S.
 */
bool lzw_decompress_file(const char *input_path, const char *output_path, bool debug);

#ifdef __cplusplus
}
#endif

#endif /* LZW_DECOMPRESS_H */

