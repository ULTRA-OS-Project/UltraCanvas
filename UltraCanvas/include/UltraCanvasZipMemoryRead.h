// include/UltraCanvasZipMemoryRead.h
// miniz's read callback over bytes held in memory, for a reader that opens a
// zip with mz_zip_reader_init instead of mz_zip_reader_init_mem.
//
// miniz's own in-memory callback adds the offset it is asked for to the
// buffer before it looks whether that offset lies inside - undefined for the
// offset a damaged central directory names, though it then copies nothing
// (ZipPackageFuzzer found it). This one compares first.
//
//     zip.m_pRead = UCZipReadMemory;
//     zip.m_pIO_opaque = &bytes;            // a std::vector<uint8_t> that outlives zip
//     mz_zip_reader_init(&zip, bytes.size(), 0);
//
// Header-only and without miniz.h, so a reader built on its own (the eBook
// archive in its tests) needs nothing more than this file.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace UltraCanvas {

// The signature of miniz's mz_file_read_func (its mz_uint64 is uint64_t). `opaque` is a
// const std::vector<uint8_t>*; the answer is the bytes copied, fewer than
// `count` at the end of the data and none beyond it.
inline size_t UCZipReadMemory(void* opaque, uint64_t offset, void* buffer, size_t count) {
    const auto* memory = static_cast<const std::vector<uint8_t>*>(opaque);
    if (!memory || offset >= memory->size()) return 0;
    const size_t n = static_cast<size_t>(
            std::min<uint64_t>(memory->size() - offset, count));
    if (n) std::memcpy(buffer, memory->data() + static_cast<size_t>(offset), n);
    return n;
}

} // namespace UltraCanvas
