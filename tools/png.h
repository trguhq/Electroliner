// Minimal PNG writer (stored deflate blocks): enough to look at a render.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned png_crc(const unsigned char* p, size_t n, unsigned c = 0) {
    c = ~c;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; }
    return ~c;
}
static void png_chunk(FILE* f, const char* type, const unsigned char* d, unsigned n) {
    unsigned char b[8] = {(unsigned char)(n >> 24), (unsigned char)(n >> 16), (unsigned char)(n >> 8), (unsigned char)n};
    memcpy(b + 4, type, 4); fwrite(b, 1, 8, f);
    if (n) fwrite(d, 1, n, f);
    unsigned c = png_crc(d, n, png_crc(b + 4, 4));
    unsigned char e[4] = {(unsigned char)(c >> 24), (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c};
    fwrite(e, 1, 4, f);
}
static bool png_write(const char* path, const unsigned char* rgba, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    unsigned char hd[13] = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w,
                            (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, 8, 2, 0, 0, 0};
    png_chunk(f, "IHDR", hd, 13);
    size_t row = (size_t)w * 3 + 1, raw = row * (size_t)h;
    unsigned char* z = (unsigned char*)malloc(raw + (size_t)h * 5 + 16); size_t n = 0;
    z[n++] = 0x78; z[n++] = 0x01;
    unsigned a = 1, b = 0;
    for (int y = 0; y < h; y++) {
        z[n++] = y == h - 1; z[n++] = (unsigned char)row; z[n++] = (unsigned char)(row >> 8);
        z[n++] = (unsigned char)~row; z[n++] = (unsigned char)(~row >> 8);
        size_t s = n; z[n++] = 0;
        for (int x = 0; x < w; x++) { const unsigned char* p = rgba + ((size_t)y * w + x) * 4; z[n++] = p[0]; z[n++] = p[1]; z[n++] = p[2]; }
        for (size_t i = s; i < n; i++) { a = (a + z[i]) % 65521; b = (b + a) % 65521; }
    }
    unsigned ad = (b << 16) | a;
    z[n++] = (unsigned char)(ad >> 24); z[n++] = (unsigned char)(ad >> 16); z[n++] = (unsigned char)(ad >> 8); z[n++] = (unsigned char)ad;
    png_chunk(f, "IDAT", z, (unsigned)n); png_chunk(f, "IEND", nullptr, 0);
    free(z); fclose(f);
    return true;
}
