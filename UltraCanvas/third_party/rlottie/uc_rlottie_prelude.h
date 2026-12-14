// uc_rlottie_prelude.h - not part of rlottie: written for UltraCanvas.
// Version: 0.2.0 - the standard headers rlottie uses, included ahead of every source: libc++ 23
//                  (MSYS2 CLANG64) no longer brings <memory> in through <future>, and vraster.h
//                  names std::shared_ptr with only <future> included (was uc_rlottie_rename.h)
// Version: 0.1.0 - rlottie's private miniz renamed
// Author: UltraCanvas Framework / ULTRA OS
//
// Force-included into every rlottie source by CMakeLists.txt here, so the
// vendored sources stay as upstream wrote them.
//
// 1. The C++ standard headers rlottie uses. Its sources lean on headers
//    pulling others in (<future> for std::shared_ptr, say), which each new
//    standard library trims; included here, a newer one does not break it.
//
// 2. rlottie compiles its own copy of miniz (src/lottie/zip/zip.cpp).
//    UltraCanvas links miniz too (third_party/miniz), so when both end up in
//    one program the same C names would be defined twice. The defines below
//    give rlottie's copies their own names. Regenerate on an update: compile
//    zip.cpp, list its defined C symbols with `nm -g --defined-only zip.o`,
//    and write one line for each name not starting with _Z.
#ifndef UC_RLOTTIE_PRELUDE_H
#define UC_RLOTTIE_PRELUDE_H

#ifdef __cplusplus
#include <algorithm>
#include <array>
#include <bitset>
#include <cassert>
#include <climits>
#include <cstdarg>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <functional>
#include <future>
#include <ios>
#include <iosfwd>
#include <istream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <ostream>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
#endif
#define miniz_def_alloc_func ucrl_miniz_def_alloc_func
#define miniz_def_free_func ucrl_miniz_def_free_func
#define miniz_def_realloc_func ucrl_miniz_def_realloc_func
#define mz_adler32 ucrl_mz_adler32
#define mz_compress ucrl_mz_compress
#define mz_compress2 ucrl_mz_compress2
#define mz_compressBound ucrl_mz_compressBound
#define mz_crc32 ucrl_mz_crc32
#define mz_deflate ucrl_mz_deflate
#define mz_deflateBound ucrl_mz_deflateBound
#define mz_deflateEnd ucrl_mz_deflateEnd
#define mz_deflateInit ucrl_mz_deflateInit
#define mz_deflateInit2 ucrl_mz_deflateInit2
#define mz_deflateReset ucrl_mz_deflateReset
#define mz_error ucrl_mz_error
#define mz_free ucrl_mz_free
#define mz_inflate ucrl_mz_inflate
#define mz_inflateEnd ucrl_mz_inflateEnd
#define mz_inflateInit ucrl_mz_inflateInit
#define mz_inflateInit2 ucrl_mz_inflateInit2
#define mz_inflateReset ucrl_mz_inflateReset
#define mz_uncompress ucrl_mz_uncompress
#define mz_uncompress2 ucrl_mz_uncompress2
#define mz_version ucrl_mz_version
#define mz_zip_add_mem_to_archive_file_in_place ucrl_mz_zip_add_mem_to_archive_file_in_place
#define mz_zip_add_mem_to_archive_file_in_place_v2 ucrl_mz_zip_add_mem_to_archive_file_in_place_v2
#define mz_zip_clear_last_error ucrl_mz_zip_clear_last_error
#define mz_zip_end ucrl_mz_zip_end
#define mz_zip_extract_archive_file_to_heap ucrl_mz_zip_extract_archive_file_to_heap
#define mz_zip_extract_archive_file_to_heap_v2 ucrl_mz_zip_extract_archive_file_to_heap_v2
#define mz_zip_get_archive_file_start_offset ucrl_mz_zip_get_archive_file_start_offset
#define mz_zip_get_archive_size ucrl_mz_zip_get_archive_size
#define mz_zip_get_central_dir_size ucrl_mz_zip_get_central_dir_size
#define mz_zip_get_cfile ucrl_mz_zip_get_cfile
#define mz_zip_get_error_string ucrl_mz_zip_get_error_string
#define mz_zip_get_last_error ucrl_mz_zip_get_last_error
#define mz_zip_get_mode ucrl_mz_zip_get_mode
#define mz_zip_get_type ucrl_mz_zip_get_type
#define mz_zip_is_zip64 ucrl_mz_zip_is_zip64
#define mz_zip_peek_last_error ucrl_mz_zip_peek_last_error
#define mz_zip_read_archive_data ucrl_mz_zip_read_archive_data
#define mz_zip_reader_end ucrl_mz_zip_reader_end
#define mz_zip_reader_extract_file_iter_new ucrl_mz_zip_reader_extract_file_iter_new
#define mz_zip_reader_extract_file_to_callback ucrl_mz_zip_reader_extract_file_to_callback
#define mz_zip_reader_extract_file_to_cfile ucrl_mz_zip_reader_extract_file_to_cfile
#define mz_zip_reader_extract_file_to_file ucrl_mz_zip_reader_extract_file_to_file
#define mz_zip_reader_extract_file_to_heap ucrl_mz_zip_reader_extract_file_to_heap
#define mz_zip_reader_extract_file_to_mem ucrl_mz_zip_reader_extract_file_to_mem
#define mz_zip_reader_extract_file_to_mem_no_alloc ucrl_mz_zip_reader_extract_file_to_mem_no_alloc
#define mz_zip_reader_extract_iter_free ucrl_mz_zip_reader_extract_iter_free
#define mz_zip_reader_extract_iter_new ucrl_mz_zip_reader_extract_iter_new
#define mz_zip_reader_extract_iter_read ucrl_mz_zip_reader_extract_iter_read
#define mz_zip_reader_extract_to_callback ucrl_mz_zip_reader_extract_to_callback
#define mz_zip_reader_extract_to_cfile ucrl_mz_zip_reader_extract_to_cfile
#define mz_zip_reader_extract_to_file ucrl_mz_zip_reader_extract_to_file
#define mz_zip_reader_extract_to_heap ucrl_mz_zip_reader_extract_to_heap
#define mz_zip_reader_extract_to_mem ucrl_mz_zip_reader_extract_to_mem
#define mz_zip_reader_extract_to_mem_no_alloc ucrl_mz_zip_reader_extract_to_mem_no_alloc
#define mz_zip_reader_file_stat ucrl_mz_zip_reader_file_stat
#define mz_zip_reader_get_filename ucrl_mz_zip_reader_get_filename
#define mz_zip_reader_get_num_files ucrl_mz_zip_reader_get_num_files
#define mz_zip_reader_init ucrl_mz_zip_reader_init
#define mz_zip_reader_init_cfile ucrl_mz_zip_reader_init_cfile
#define mz_zip_reader_init_file ucrl_mz_zip_reader_init_file
#define mz_zip_reader_init_file_v2 ucrl_mz_zip_reader_init_file_v2
#define mz_zip_reader_init_file_v2_rpb ucrl_mz_zip_reader_init_file_v2_rpb
#define mz_zip_reader_init_mem ucrl_mz_zip_reader_init_mem
#define mz_zip_reader_is_file_a_directory ucrl_mz_zip_reader_is_file_a_directory
#define mz_zip_reader_is_file_encrypted ucrl_mz_zip_reader_is_file_encrypted
#define mz_zip_reader_is_file_supported ucrl_mz_zip_reader_is_file_supported
#define mz_zip_reader_locate_file ucrl_mz_zip_reader_locate_file
#define mz_zip_reader_locate_file_v2 ucrl_mz_zip_reader_locate_file_v2
#define mz_zip_set_last_error ucrl_mz_zip_set_last_error
#define mz_zip_validate_archive ucrl_mz_zip_validate_archive
#define mz_zip_validate_file ucrl_mz_zip_validate_file
#define mz_zip_validate_file_archive ucrl_mz_zip_validate_file_archive
#define mz_zip_validate_mem_archive ucrl_mz_zip_validate_mem_archive
#define mz_zip_writer_add_cfile ucrl_mz_zip_writer_add_cfile
#define mz_zip_writer_add_file ucrl_mz_zip_writer_add_file
#define mz_zip_writer_add_from_zip_reader ucrl_mz_zip_writer_add_from_zip_reader
#define mz_zip_writer_add_mem ucrl_mz_zip_writer_add_mem
#define mz_zip_writer_add_mem_ex ucrl_mz_zip_writer_add_mem_ex
#define mz_zip_writer_add_mem_ex_v2 ucrl_mz_zip_writer_add_mem_ex_v2
#define mz_zip_writer_add_read_buf_callback ucrl_mz_zip_writer_add_read_buf_callback
#define mz_zip_writer_end ucrl_mz_zip_writer_end
#define mz_zip_writer_finalize_archive ucrl_mz_zip_writer_finalize_archive
#define mz_zip_writer_finalize_heap_archive ucrl_mz_zip_writer_finalize_heap_archive
#define mz_zip_writer_init ucrl_mz_zip_writer_init
#define mz_zip_writer_init_cfile ucrl_mz_zip_writer_init_cfile
#define mz_zip_writer_init_file ucrl_mz_zip_writer_init_file
#define mz_zip_writer_init_file_v2 ucrl_mz_zip_writer_init_file_v2
#define mz_zip_writer_init_from_reader ucrl_mz_zip_writer_init_from_reader
#define mz_zip_writer_init_from_reader_v2 ucrl_mz_zip_writer_init_from_reader_v2
#define mz_zip_writer_init_from_reader_v2_noreopen ucrl_mz_zip_writer_init_from_reader_v2_noreopen
#define mz_zip_writer_init_heap ucrl_mz_zip_writer_init_heap
#define mz_zip_writer_init_heap_v2 ucrl_mz_zip_writer_init_heap_v2
#define mz_zip_writer_init_v2 ucrl_mz_zip_writer_init_v2
#define mz_zip_zero_struct ucrl_mz_zip_zero_struct
#define tdefl_compress ucrl_tdefl_compress
#define tdefl_compress_buffer ucrl_tdefl_compress_buffer
#define tdefl_compress_mem_to_heap ucrl_tdefl_compress_mem_to_heap
#define tdefl_compress_mem_to_mem ucrl_tdefl_compress_mem_to_mem
#define tdefl_compress_mem_to_output ucrl_tdefl_compress_mem_to_output
#define tdefl_compressor_alloc ucrl_tdefl_compressor_alloc
#define tdefl_compressor_free ucrl_tdefl_compressor_free
#define tdefl_create_comp_flags_from_zip_params ucrl_tdefl_create_comp_flags_from_zip_params
#define tdefl_get_adler32 ucrl_tdefl_get_adler32
#define tdefl_get_prev_return_status ucrl_tdefl_get_prev_return_status
#define tdefl_init ucrl_tdefl_init
#define tdefl_write_image_to_png_file_in_memory ucrl_tdefl_write_image_to_png_file_in_memory
#define tdefl_write_image_to_png_file_in_memory_ex ucrl_tdefl_write_image_to_png_file_in_memory_ex
#define tinfl_decompress ucrl_tinfl_decompress
#define tinfl_decompress_mem_to_callback ucrl_tinfl_decompress_mem_to_callback
#define tinfl_decompress_mem_to_heap ucrl_tinfl_decompress_mem_to_heap
#define tinfl_decompress_mem_to_mem ucrl_tinfl_decompress_mem_to_mem
#define tinfl_decompressor_alloc ucrl_tinfl_decompressor_alloc
#define tinfl_decompressor_free ucrl_tinfl_decompressor_free
#endif
