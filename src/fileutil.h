#ifndef LZW_FILEUTIL_H
#define LZW_FILEUTIL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Verifica se o caminho informado existe e é um diretório.
 *
 * Em sistemas POSIX, fopen(dir, "rb") pode ter sucesso em diretórios;
 * detectar diretórios explicitamente garante erro imediato e portável
 * tanto na compressão quanto na descompressão.
 */
bool lzw_is_directory(const char *path);

/*
 * Verifica se dois caminhos referem-se ao MESMO arquivo físico.
 *
 * Uma simples comparação textual (strcmp) não basta: "a.txt", "./a.txt",
 * "dir/../a.txt", "A.TXT" (Windows), links simbólicos e hard links apontam
 * para o mesmo arquivo com strings diferentes. Abrir a saída com "wb" nesses
 * casos truncaria a entrada antes de ela ser lida, destruindo os dados.
 *
 * Implementação portável:
 *   - POSIX (Linux/Ubuntu): stat() e comparação de (st_dev, st_ino).
 *   - Windows: GetFileInformationByHandle() e comparação de
 *     (dwVolumeSerialNumber, nFileIndexHigh, nFileIndexLow), com fallback
 *     para caminhos completos normalizados (GetFullPathNameA).
 *
 * Retorna false se algum dos caminhos não existir (ex.: saída ainda não criada).
 */
bool lzw_same_file(const char *path_a, const char *path_b);

#ifdef __cplusplus
}
#endif

#endif /* LZW_FILEUTIL_H */
