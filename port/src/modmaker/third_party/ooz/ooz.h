// The Mod Maker's entry to ooz's Kraken decompressor (kraken.cpp, (C) 2016 Powzix, GPL-3.0-or-later).
#pragma once
#include <stddef.h>

// The `src_size` bytes of a Kraken stream into `dst`, exactly `dst_size` bytes; false if the data is damaged.
bool ooz_decompress(const unsigned char *src, size_t src_size, unsigned char *dst, size_t dst_size);
