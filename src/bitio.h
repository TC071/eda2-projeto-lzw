#ifndef LZW_BITIO_H
#define LZW_BITIO_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Estrutura para empacotamento e escrita de bits (MSB-first) */
typedef struct {
    FILE *file;
    uint64_t bit_buffer;
    int num_bits;
} BitWriter;

/* Estrutura para leitura e desempacotamento de bits (MSB-first) */
typedef struct {
    FILE *file;
    uint64_t bit_buffer;
    int num_bits;
} BitReader;

/* Inicializa o escritor de bits */
void bit_writer_init(BitWriter *bw, FILE *out_file);

/* Escreve um código de 'bit_width' bits usando convenção MSB-first. Retorna true em sucesso. */
bool bit_writer_write(BitWriter *bw, uint32_t code, int bit_width);

/* Descarrega os bits restantes alinhando ao próximo limite de byte (padding com zeros) */
bool bit_writer_flush(BitWriter *bw);

/* Inicializa o leitor de bits */
void bit_reader_init(BitReader *br, FILE *in_file);

/* Lê um código de 'bit_width' bits usando convenção MSB-first. Retorna true se leu com sucesso, false se EOF/erro. */
bool bit_reader_read(BitReader *br, int bit_width, uint32_t *out_code);

/* Verifica se os bits residuais de padding no buffer do leitor são todos zero (< 8 bits). */
bool bit_reader_validate_padding(const BitReader *br);

#ifdef __cplusplus
}
#endif

#endif /* LZW_BITIO_H */

