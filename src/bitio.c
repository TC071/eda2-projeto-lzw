#include "bitio.h"

void bit_writer_init(BitWriter *bw, FILE *out_file) {
    if (!bw) return;
    bw->file = out_file;
    bw->bit_buffer = 0;
    bw->num_bits = 0;
}

bool bit_writer_write(BitWriter *bw, uint32_t code, int bit_width) {
    if (!bw || !bw->file || bit_width <= 0 || bit_width > 32) {
        return false;
    }

    uint64_t mask = (1ULL << bit_width) - 1ULL;
    bw->bit_buffer = (bw->bit_buffer << bit_width) | (code & mask);
    bw->num_bits += bit_width;

    while (bw->num_bits >= 8) {
        int shift = bw->num_bits - 8;
        uint8_t byte = (uint8_t)((bw->bit_buffer >> shift) & 0xFF);
        if (fputc(byte, bw->file) == EOF) {
            return false;
        }
        bw->num_bits -= 8;
    }
    return true;
}

bool bit_writer_flush(BitWriter *bw) {
    if (!bw || !bw->file) {
        return false;
    }
    if (bw->num_bits > 0) {
        uint8_t byte = (uint8_t)((bw->bit_buffer << (8 - bw->num_bits)) & 0xFF);
        if (fputc(byte, bw->file) == EOF) {
            return false;
        }
        bw->num_bits = 0;
        bw->bit_buffer = 0;
    }
    return (fflush(bw->file) == 0);
}

void bit_reader_init(BitReader *br, FILE *in_file) {
    if (!br) return;
    br->file = in_file;
    br->bit_buffer = 0;
    br->num_bits = 0;
}

bool bit_reader_read(BitReader *br, int bit_width, uint32_t *out_code) {
    if (!br || !br->file || !out_code || bit_width <= 0 || bit_width > 32) {
        return false;
    }

    while (br->num_bits < bit_width) {
        int byte = fgetc(br->file);
        if (byte == EOF) {
            break;
        }
        br->bit_buffer = (br->bit_buffer << 8) | (uint8_t)byte;
        br->num_bits += 8;
    }

    if (br->num_bits < bit_width) {
        return false;
    }

    int shift = br->num_bits - bit_width;
    uint32_t mask = (bit_width == 32) ? 0xFFFFFFFFU : ((1U << bit_width) - 1U);
    *out_code = (uint32_t)((br->bit_buffer >> shift) & mask);
    br->num_bits -= bit_width;
    return true;
}

bool bit_reader_validate_padding(const BitReader *br) {
    if (!br || br->num_bits < 0 || br->num_bits >= 8) {
        return false;
    }
    if (br->num_bits == 0) {
        return true;
    }
    uint64_t mask = (1ULL << br->num_bits) - 1ULL;
    return (br->bit_buffer & mask) == 0;
}

