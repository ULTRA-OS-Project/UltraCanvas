// libspecific/Cairo/qoi.cpp
// Standalone QOI (Quite OK Image) codec implementation.
//
// This is the single translation unit that compiles the header-only qoi.h
// implementation, so qoi_encode / qoi_decode / qoi_read / qoi_write are
// available to the whole library WITHOUT depending on any optional component.
// QOI is a self-contained codec — it must not be coupled to libvips (the vips
// foreign loader in VipsQOILoader.cpp is a separate, vips-gated consumer of
// these symbols, not their owner). Everything else just includes qoi.h for the
// declarations and links against the symbols defined here.
//
// qoi_decode here is qoi.h's behind one check of ours. The header of a .qoi
// names a width and a height, and qoi.h allocates and fills what they say up
// to 400 million pixels whatever the file holds: 22 bytes could ask for
// 1.6 GB and the seconds it takes to fill them, in a file display that
// decodes every image in a folder. A byte of QOI data is at most a run of 62
// pixels, so an image cannot have more than 62 for each byte after the
// header; one that claims more is refused before anything is allocated.
// qoi.h itself stays as upstream has it - its decoder is compiled under
// another name and wrapped. (qoi_read, which nothing here calls, still
// reaches the unwrapped one.)
//
// Version: 1.1.0 - qoi_decode refuses an image larger than its data can hold
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#define QOI_IMPLEMENTATION
#define qoi_decode qoi_decode_unchecked
#include "qoi.h"
#undef qoi_decode

extern "C" void *qoi_decode(const void *data, int size, qoi_desc *desc, int channels) {
    const int overhead = QOI_HEADER_SIZE + static_cast<int>(sizeof(qoi_padding));
    if (data == nullptr || size < overhead) {
        return nullptr;
    }
    const unsigned char *bytes = static_cast<const unsigned char *>(data);
    const unsigned long long width = (static_cast<unsigned long long>(bytes[4]) << 24) | (bytes[5] << 16) |
                                     (bytes[6] << 8) | bytes[7];
    const unsigned long long height = (static_cast<unsigned long long>(bytes[8]) << 24) | (bytes[9] << 16) |
                                      (bytes[10] << 8) | bytes[11];
    const unsigned long long longestRun = 62;
    if (width * height > static_cast<unsigned long long>(size - overhead) * longestRun) {
        return nullptr;
    }
    return qoi_decode_unchecked(data, size, desc, channels);
}
