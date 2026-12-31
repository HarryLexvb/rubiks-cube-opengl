#ifndef PRUNETABLE_HELPERS_H
#define PRUNETABLE_HELPERS_H

#include <stddef.h>

// Format of each cache file (explicit, versioned, everything little-endian):
//   0   magic "CCTB" (4)
//   4   format version (u32) = CACHE_VERSION
//   8   table identifier (32 bytes, NUL padded)
//   40  size of each element in bytes (u32)
//   44  number of elements (u64)
//   52  data bytes (u64) = size * elements
//   60  FNV-1a checksum of the data (u32)
//   64  FNV-1a checksum of the previous 64 header bytes (u32)
//   68  reserved, must be 0 (u32)
//   72  table data
// The file is EXACTLY 72 + data bytes long. A file of another format (e.g. the previous one, without a header) is
// rejected as "old format" and the table is recomputed; it is never interpreted.
inline constexpr int CACHE_VERSION = 3;
inline constexpr int CACHE_HEADER = 72;
// Semantic validation of data ALREADY read and with a correct checksum: 1 if all the values are in the real domain
// of the table, 0 if not. It is called before the table is used as an index for anything.
typedef int (*cache_validator_t)(const void* data, size_t bytes);

int make_dir(const char* cache_dir);
// 0 = table loaded and valid; non-zero = it must be recomputed (missing, different format/version/identifier,
// wrong size or checksum, or out-of-domain values). 'elem_size' is the size of each element.
int check_cached_table(const char* name, void* ptr, int len, const char* cache_dir, int elem_size = 1,
                       cache_validator_t validate = nullptr);
void dump_to_file(void* ptr, int len, const char* name, const char* cache_dir, int elem_size = 1);

#endif
