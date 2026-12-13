/*
 * Utilitários de sistema de arquivos com implementação específica por plataforma.
 * Em POSIX, _POSIX_C_SOURCE precisa ser definido antes de qualquer #include para
 * expor stat() e S_ISDIR() quando compilado em modo estrito (-std=c11).
 */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "fileutil.h"
#include <string.h>

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

bool lzw_is_directory(const char *path) {
    if (!path || path[0] == '\0') return false;
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

/* Obtém o identificador único (volume + índice) do arquivo apontado por path. */
static bool win_file_id(const char *path, BY_HANDLE_FILE_INFORMATION *info) {
    /* Apenas leitura de atributos; compartilhamento total para não conflitar com outros handles.
       FILE_FLAG_BACKUP_SEMANTICS permite também abrir diretórios. */
    HANDLE h = CreateFileA(path, FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    BOOL ok = GetFileInformationByHandle(h, info);
    CloseHandle(h);
    return ok != 0;
}

/* Fallback: compara os caminhos absolutos normalizados (sem distinção de maiúsculas). */
static bool win_same_full_path(const char *path_a, const char *path_b) {
    char full_a[MAX_PATH];
    char full_b[MAX_PATH];
    DWORD la = GetFullPathNameA(path_a, MAX_PATH, full_a, NULL);
    DWORD lb = GetFullPathNameA(path_b, MAX_PATH, full_b, NULL);
    if (la == 0 || la >= MAX_PATH || lb == 0 || lb >= MAX_PATH) {
        return false;
    }
    return lstrcmpiA(full_a, full_b) == 0;
}

bool lzw_same_file(const char *path_a, const char *path_b) {
    if (!path_a || !path_b) return false;
    if (strcmp(path_a, path_b) == 0) return true;

    BY_HANDLE_FILE_INFORMATION ia;
    BY_HANDLE_FILE_INFORMATION ib;
    if (win_file_id(path_a, &ia) && win_file_id(path_b, &ib)) {
        /* Em sistemas como ReFS, o índice de 64 bits pode vir zerado (IDs de 128 bits);
           só confiamos na comparação por índice quando ele é não nulo. */
        if ((ia.nFileIndexHigh != 0 || ia.nFileIndexLow != 0) &&
            (ib.nFileIndexHigh != 0 || ib.nFileIndexLow != 0)) {
            return ia.dwVolumeSerialNumber == ib.dwVolumeSerialNumber &&
                   ia.nFileIndexHigh == ib.nFileIndexHigh &&
                   ia.nFileIndexLow == ib.nFileIndexLow;
        }
    }

    /* Algum arquivo não pôde ser consultado (ex.: saída ainda inexistente) ou índice indisponível */
    return win_same_full_path(path_a, path_b);
}

#else /* POSIX */

#include <sys/stat.h>

bool lzw_is_directory(const char *path) {
    if (!path || path[0] == '\0') return false;
    struct stat st;
    return (stat(path, &st) == 0) && S_ISDIR(st.st_mode);
}

bool lzw_same_file(const char *path_a, const char *path_b) {
    if (!path_a || !path_b) return false;
    if (strcmp(path_a, path_b) == 0) return true;

    struct stat sa;
    struct stat sb;
    /* stat() segue links simbólicos; hard links compartilham o mesmo inode */
    if (stat(path_a, &sa) != 0 || stat(path_b, &sb) != 0) {
        return false; /* Algum caminho não existe: não podem ser o mesmo arquivo */
    }
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

#endif
