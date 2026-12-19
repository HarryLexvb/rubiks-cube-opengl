#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include "platform.h"
#include "prunetable_helpers.h"
#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

static uint32_t fnv1a(const void* data, size_t len, uint32_t seed) {
    const unsigned char* p = (const unsigned char*)data;
    uint32_t h = seed;
    size_t i;
    for (i = 0; i < len; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}
static uint32_t cache_checksum(const void* data, size_t len) { return fnv1a(data, len, 2166136261u); }

static void put_u32(unsigned char* d, uint32_t v) {
    int i;
    for (i = 0; i < 4; i++) d[i] = (unsigned char)(v >> (8 * i));
}
static void put_u64(unsigned char* d, uint64_t v) {
    int i;
    for (i = 0; i < 8; i++) d[i] = (unsigned char)(v >> (8 * i));
}
static uint32_t read_u32(const unsigned char* d) {
    uint32_t v = 0;
    int i;
    for (i = 3; i >= 0; i--) v = (v << 8) | d[i];
    return v;
}
static uint64_t read_u64(const unsigned char* d) {
    uint64_t v = 0;
    int i;
    for (i = 7; i >= 0; i--) v = (v << 8) | d[i];
    return v;
}

// Builds the 64-byte header for a table. Returns 0 if the identifier does not fit (32 bytes with NUL).
static int build_header(unsigned char* h, const char* name, int elem_size, int len, uint32_t data_checksum) {
    size_t n = strlen(name);
    if (n >= 32 || elem_size <= 0 || len < 0 || len % elem_size != 0) return 0;
    memset(h, 0, CACHE_HEADER);
    memcpy(h, "CCTB", 4);
    put_u32(h + 4, CACHE_VERSION);
    memcpy(h + 8, name, n);
    put_u32(h + 40, (uint32_t)elem_size);
    put_u64(h + 44, (uint64_t)(len / elem_size));
    put_u64(h + 52, (uint64_t)len);
    put_u32(h + 60, data_checksum);
    put_u32(h + 64, cache_checksum(h, 64));
    return 1;
}

char* join_path(const char* dir, const char* filename) {
    size_t path_len = strnlen(dir, 500);
    size_t file_len = strnlen(filename, 30);
    char* fpath;
    if (path_len == 500) { return nullptr; }
    fpath = (char*)calloc(path_len + file_len + 2, 1);
    if (fpath == nullptr) { return nullptr; }
    memcpy(fpath, dir, path_len);
    fpath[path_len] = '/';
    memcpy(fpath + path_len + 1, filename, file_len);
    return fpath;
}

// Returns 0 if the table was loaded completely, with correct header/identifier/size/checksums and values within the
// domain; non-zero if it must be recomputed. The data is read directly into 'ptr', but until EVERYTHING is correct the
// caller does not use it (initPruning recomputes the whole table if this function does not return 0).
int check_cached_table(const char* name, void* ptr, int len, const char* cache_dir, int elem_size,
                       cache_validator_t validate) {
    int res = 1;
    FILE* f;
    char* fname = join_path(cache_dir, name);
    if (fname == nullptr) {
        fprintf(stderr, "Path to cache tables is too long\n");
        return -1;
    }

    f = platform::open_file(fname, "rb");
    if (f == nullptr) {
        fprintf(stderr, "Cache table %s was not found. Recalculating.\n", fname);
    } else {
        unsigned char h[CACHE_HEADER], expected[CACHE_HEADER];
        const char* reason = nullptr;
        if (fread(h, 1, CACHE_HEADER, f) != CACHE_HEADER) {
            reason = "is incomplete (no header)";
        } else if (memcmp(h, "CCTB", 4) != 0) {
            reason = "has an old or unknown format";
        } else if (read_u32(h + 4) != CACHE_VERSION) {
            reason = "has an incompatible version";
        } else if (cache_checksum(h, 64) != read_u32(h + 64) || read_u32(h + 68) != 0) {
            reason = "has a corrupt header";
        } else if (!build_header(expected, name, elem_size, len, 0)) {
            reason = "has an invalid identifier (internal error)";
        } else if (memcmp(h + 8, expected + 8, 32) != 0) {
            reason = "belongs to another table";
        } else if (read_u32(h + 40) != (uint32_t)elem_size || read_u64(h + 44) != (uint64_t)(len / elem_size) ||
                   read_u64(h + 52) != (uint64_t)len) {
            reason = "has a different size";
        } else if (fread(ptr, 1, (size_t)len, f) != (size_t)len || fgetc(f) != EOF) {
            reason = "is truncated or has trailing data";
        } else if (cache_checksum(ptr, (size_t)len) != read_u32(h + 60)) {
            reason = "is corrupt (checksum)";
        } else if (validate != nullptr && !validate(ptr, (size_t)len)) {
            reason = "has values outside the table domain";
        }
        if (reason == nullptr)
            res = 0;
        else
            fprintf(stderr, "Cache table %s %s. Recalculating.\n", fname, reason);
        fclose(f);
    }
    free(fname);
    return res;
}

int make_dir(const char* cache_dir) { return platform::make_directory(cache_dir); }

// Writes to a temporary file and only renames it at the end: an interrupted write
// never leaves a half-written cache under the final name.
void dump_to_file(void* ptr, int len, const char* name, const char* cache_dir, int elem_size) {
    int status;
    char *fname, *tmp;
    size_t n;
    FILE* f;
    int ok = 0;

    status = make_dir(cache_dir);
    if (status != 0 && errno != EEXIST) {
        fprintf(stderr, "cannot create cache tables directory\n");
        return;
    }
    fname = join_path(cache_dir, name);
    if (fname == nullptr) {
        fprintf(stderr, "Path to cache tables is too long\n");
        return;
    }
    n = strlen(fname);
    tmp = (char*)calloc(n + 48, 1);
    if (tmp == nullptr) {
        free(fname);
        return;
    }
    {   // temporary file unique per process and per call: two simultaneous instances do not clash
        static unsigned int counter = 0;
        unsigned long pid = platform::process_id();
        snprintf(tmp, n + 48, "%s.tmp.%lu.%u", fname, pid, ++counter);
    }

    f = platform::open_file(tmp, "wb");
    if (f != nullptr) {
        unsigned char h[CACHE_HEADER];
        if (build_header(h, name, elem_size, len, cache_checksum(ptr, (size_t)len))) {
            ok = fwrite(h, 1, CACHE_HEADER, f) == CACHE_HEADER && fwrite(ptr, 1, (size_t)len, f) == (size_t)len;
        }
        if (fclose(f) != 0) ok = 0;
    }
    if (ok) {
        // Atomic replacement: the previous cache only disappears when the new one is already complete.
        int replaced = platform::replace_file(tmp, fname);   // MoveFileEx on Windows; fsync + rename(2) on POSIX
        if (!replaced) {
            fprintf(stderr, "cannot replace cache table %s\n", fname);
            platform::remove_file(tmp);
        }
    } else {
        fprintf(stderr, "cannot write cache table %s\n", fname);
        if (f != nullptr) platform::remove_file(tmp);
    }
    free(tmp);
    free(fname);
}
