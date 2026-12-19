#include "core_memory.h"
#include <sys/types.h>
#include <cstdio>
#include "prunetable_helpers.h"
#include "coordcube.h"
#include "cubiecube.h"

short twistMove[N_TWIST][N_MOVE];
short flipMove[N_FLIP][N_MOVE];
short parityMove[2][18] = {{1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1},
                           {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}};
short FRtoBR_Move[N_FRtoBR][N_MOVE];
short URFtoDLF_Move[N_URFtoDLF][N_MOVE] = {{0}};
short URtoDF_Move[N_URtoDF][N_MOVE] = {{0}};
short URtoUL_Move[N_URtoUL][N_MOVE] = {{0}};
short UBtoDF_Move[N_UBtoDF][N_MOVE] = {{0}};
short MergeURtoULandUBtoDF[336][336] = {{0}};
signed char Slice_URFtoDLF_Parity_Prun[N_SLICE2 * N_URFtoDLF * N_PARITY / 2] = {0};
signed char Slice_URtoDF_Parity_Prun[N_SLICE2 * N_URtoDF * N_PARITY / 2] = {0};
signed char Slice_Twist_Prun[N_SLICE1 * N_TWIST / 2 + 1] = {0};
signed char Slice_Flip_Prun[N_SLICE1 * N_FLIP / 2] = {0};

int PRUNING_INITED = 0;

void move(coordcube_t* coordcube, int m, const char* cache_dir) {
    if (PRUNING_INITED == 0 && initPruning(cache_dir) != 0) {
        return;   // without tables the state cannot advance
    }
    coordcube->twist = twistMove[coordcube->twist][m];
    coordcube->flip = flipMove[coordcube->flip][m];
    coordcube->parity = parityMove[coordcube->parity][m];
    coordcube->FRtoBR = FRtoBR_Move[coordcube->FRtoBR][m];
    coordcube->URFtoDLF = URFtoDLF_Move[coordcube->URFtoDLF][m];
    coordcube->URtoUL = URtoUL_Move[coordcube->URtoUL][m];
    coordcube->UBtoDF = UBtoDF_Move[coordcube->UBtoDF][m];
    if (coordcube->URtoUL < 336 && coordcube->UBtoDF < 336)   // updated only if UR,UF,UL,UB,DR,DF
        // are not in UD-slice
        coordcube->URtoDF = MergeURtoULandUBtoDF[coordcube->URtoUL][coordcube->UBtoDF];
}

coordcube_t* get_coordcube(cubiecube_t* cubiecube) {
    coordcube_t* result = (coordcube_t*)cc_calloc(1, sizeof(coordcube_t));
    if (result == nullptr) return nullptr;

    result->twist = getTwist(cubiecube);
    result->flip = getFlip(cubiecube);
    result->parity = cornerParity(cubiecube);
    result->FRtoBR = getFRtoBR(cubiecube);
    result->URFtoDLF = getURFtoDLF(cubiecube);
    result->URtoUL = getURtoUL(cubiecube);
    result->UBtoDF = getUBtoDF(cubiecube);
    result->URtoDF = getURtoDF(cubiecube);   // only needed in phase2

    return result;
}

// ---------------------------------------------------------------------------------------------
// REAL domains of each cache table (semantic validation before using anything as an index).
// Measured on generated tables and fixed here; a cache with an out-of-domain value is rejected and recomputed.
//   * Move tables: each value is the resulting coordinate, in [0, N-1] of its coordinate.
//   * URtoDF_Move: ONLY the columns of the 10 phase 2 moves (U U2 U' D D2 D' R2 L2 F2 B2) are bounded
//     to [0, N_URtoDF-1]; the other columns hold meaningless values (never read) that can be any short.
//   * MergeURtoULandUBtoDF: -1 (impossible combination, legitimate sentinel) or [0, N_URtoDF-1].
//   * Pruning tables (nibbles): depths 0..14. Nibble 15 means "unvisited": it cannot appear in a complete table,
//     except the final padding nibble of Slice_Twist_Prun (its size is odd), which must be exactly 15. Exactly one
//     nibble is 0 (the solved state, index 0).
// ---------------------------------------------------------------------------------------------
static int shorts_in_range(const void* d, size_t bytes, int minimum, int maximum) {
    const short* v = (const short*)d;
    size_t i, n = bytes / sizeof(short);
    for (i = 0; i < n; i++)
        if (v[i] < minimum || v[i] > maximum) return 0;
    return 1;
}
static int val_twist(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_TWIST - 1); }
static int val_flip(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_FLIP - 1); }
static int val_frtobr(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_FRtoBR - 1); }
static int val_urftodlf(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_URFtoDLF - 1); }
static int val_urtoul(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_URtoUL - 1); }
static int val_ubtodf(const void* d, size_t b) { return shorts_in_range(d, b, 0, N_UBtoDF - 1); }
static int val_merge(const void* d, size_t b) { return shorts_in_range(d, b, -1, N_URtoDF - 1); }
static int val_urtodf(const void* d, size_t bytes) {
    static const int phase2[N_MOVE] = {1, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 1, 0, 1, 0, 0, 1, 0};
    const short* v = (const short*)d;
    size_t i, n = bytes / sizeof(short);
    for (i = 0; i < n; i++)
        if (phase2[i % N_MOVE] && (v[i] < 0 || v[i] > N_URtoDF - 1)) return 0;
    return 1;
}
static int nibbles_valid(const void* d, size_t bytes, int final_padding) {
    const unsigned char* v = (const unsigned char*)d;
    size_t i, nib = bytes * 2, zeros = 0;
    for (i = 0; i < nib; i++) {
        int x = (i & 1) == 0 ? (v[i / 2] & 0x0f) : ((v[i / 2] >> 4) & 0x0f);
        if (final_padding && i == nib - 1) {
            if (x != 15) return 0;
            continue;
        }   // final padding: must be exactly 15
        if (x == 15) return 0;   // "unvisited": invalid in a complete table
        if (x == 0) zeros++;
    }
    return zeros == 1 && (v[0] & 0x0f) == 0;
}
static int val_prun(const void* d, size_t b) { return nibbles_valid(d, b, 0); }
static int val_prun_twist(const void* d, size_t b) { return nibbles_valid(d, b, 1); }

// Returns 0 if everything was loaded, -1 if an allocation failed and -2 if cancellation was requested (in both cases
// PRUNING_INITED stays at 0 and no file of the table in progress is written). Cancellation is queried between tables
// and at each level of the long computations of the pruning tables.
int initPruning(const char* cache_dir, const std::atomic<int>* cancel) {
    cubiecube_t* a;
    cubiecube_t* moveCube = get_moveCube();

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("twistMove", (void*)twistMove, sizeof(twistMove), cache_dir, 2, val_twist) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_TWIST; i++) {
            setTwist(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    cornerMultiply(a, &moveCube[j]);
                    twistMove[i][3 * j + k] = getTwist(a);
                }
                cornerMultiply(a, &moveCube[j]);   // 4. faceturn restores
            }
        }
        cc_free(a);
        dump_to_file((void*)twistMove, sizeof(twistMove), "twistMove", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("flipMove", (void*)flipMove, sizeof(flipMove), cache_dir, 2, val_flip) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_FLIP; i++) {
            setFlip(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    edgeMultiply(a, &moveCube[j]);
                    flipMove[i][3 * j + k] = getFlip(a);
                }
                edgeMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)flipMove, sizeof(flipMove), "flipMove", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("FRtoBR_Move", (void*)FRtoBR_Move, sizeof(FRtoBR_Move), cache_dir, 2, val_frtobr) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_FRtoBR; i++) {
            setFRtoBR(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    edgeMultiply(a, &moveCube[j]);
                    FRtoBR_Move[i][3 * j + k] = getFRtoBR(a);
                }
                edgeMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)FRtoBR_Move, sizeof(FRtoBR_Move), "FRtoBR_Move", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("URFtoDLF_Move", (void*)URFtoDLF_Move, sizeof(URFtoDLF_Move), cache_dir, 2, val_urftodlf) !=
        0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_URFtoDLF; i++) {
            setURFtoDLF(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    cornerMultiply(a, &moveCube[j]);
                    URFtoDLF_Move[i][3 * j + k] = getURFtoDLF(a);
                }
                cornerMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)URFtoDLF_Move, sizeof(URFtoDLF_Move), "URFtoDLF_Move", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("URtoDF_Move", (void*)URtoDF_Move, sizeof(URtoDF_Move), cache_dir, 2, val_urtodf) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_URtoDF; i++) {
            setURtoDF(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    edgeMultiply(a, &moveCube[j]);
                    URtoDF_Move[i][3 * j + k] = (short)getURtoDF(a);
                    // Table values are only valid for phase 2 moves!
                    // For phase 1 moves, casting to short is not possible.
                }
                edgeMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)URtoDF_Move, sizeof(URtoDF_Move), "URtoDF_Move", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("URtoUL_Move", (void*)URtoUL_Move, sizeof(URtoUL_Move), cache_dir, 2, val_urtoul) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_URtoUL; i++) {
            setURtoUL(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    edgeMultiply(a, &moveCube[j]);
                    URtoUL_Move[i][3 * j + k] = getURtoUL(a);
                }
                edgeMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)URtoUL_Move, sizeof(URtoUL_Move), "URtoUL_Move", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("UBtoDF_Move", (void*)UBtoDF_Move, sizeof(UBtoDF_Move), cache_dir, 2, val_ubtodf) != 0) {
        short i;
        int k, j;
        a = get_cubiecube();
        if (a == nullptr) return -1;   // memory failure: PRUNING_INITED stays at 0
        for (i = 0; i < N_UBtoDF; i++) {
            setUBtoDF(a, i);
            for (j = 0; j < 6; j++) {
                for (k = 0; k < 3; k++) {
                    edgeMultiply(a, &moveCube[j]);
                    UBtoDF_Move[i][3 * j + k] = getUBtoDF(a);
                }
                edgeMultiply(a, &moveCube[j]);
            }
        }
        cc_free(a);
        dump_to_file((void*)UBtoDF_Move, sizeof(UBtoDF_Move), "UBtoDF_Move", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("MergeURtoULandUBtoDF", (void*)MergeURtoULandUBtoDF, sizeof(MergeURtoULandUBtoDF), cache_dir,
                           2, val_merge) != 0) {
        // for i, j <336 the six edges UR,UF,UL,UB,DR,DF are not in the
        // UD-slice and the index is <20160
        short uRtoUL, uBtoDF;
        for (uRtoUL = 0; uRtoUL < 336; uRtoUL++) {
            for (uBtoDF = 0; uBtoDF < 336; uBtoDF++) {
                MergeURtoULandUBtoDF[uRtoUL][uBtoDF] =
                    (short)getURtoDF_standalone(uRtoUL, uBtoDF);   // without per-pair allocations
            }
        }
        dump_to_file((void*)MergeURtoULandUBtoDF, sizeof(MergeURtoULandUBtoDF), "MergeURtoULandUBtoDF", cache_dir, 2);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("Slice_URFtoDLF_Parity_Prun", (void*)Slice_URFtoDLF_Parity_Prun,
                           sizeof(Slice_URFtoDLF_Parity_Prun), cache_dir, 1, val_prun) != 0) {
        int depth = 0, done = 1;
        int i, j;
        for (i = 0; i < N_SLICE2 * N_URFtoDLF * N_PARITY / 2; i++) Slice_URFtoDLF_Parity_Prun[i] = -1;
        setPruning(Slice_URFtoDLF_Parity_Prun, 0, 0);
        while (done != N_SLICE2 * N_URFtoDLF * N_PARITY) {
            if (cancel != nullptr && cancel->load() != 0) return -2;
            // printf("%d %d %d\n", done, N_SLICE2 * N_URFtoDLF * N_PARITY, depth);
            for (i = 0; i < N_SLICE2 * N_URFtoDLF * N_PARITY; i++) {
                int parity = i % 2;
                int URFtoDLF = (i / 2) / N_SLICE2;
                int slice = (i / 2) % N_SLICE2;
                if (getPruning(Slice_URFtoDLF_Parity_Prun, i) == depth) {
                    for (j = 0; j < 18; j++) {
                        int newSlice;
                        int newURFtoDLF;
                        int newParity;
                        switch (j) {
                        case 3:
                        case 5:
                        case 6:
                        case 8:
                        case 12:
                        case 14:
                        case 15:
                        case 17:
                            continue;
                        default:
                            newSlice = FRtoBR_Move[slice][j];
                            newURFtoDLF = URFtoDLF_Move[URFtoDLF][j];
                            newParity = parityMove[parity][j];
                            if (getPruning(Slice_URFtoDLF_Parity_Prun,
                                           (N_SLICE2 * newURFtoDLF + newSlice) * 2 + newParity) == 0x0f) {
                                setPruning(Slice_URFtoDLF_Parity_Prun,
                                           (N_SLICE2 * newURFtoDLF + newSlice) * 2 + newParity,
                                           (signed char)(depth + 1));
                                done++;
                            }
                        }
                    }
                }
            }
            depth++;
        }
        dump_to_file((void*)Slice_URFtoDLF_Parity_Prun, sizeof(Slice_URFtoDLF_Parity_Prun),
                     "Slice_URFtoDLF_Parity_Prun", cache_dir, 1);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("Slice_URtoDF_Parity_Prun", (void*)Slice_URtoDF_Parity_Prun,
                           sizeof(Slice_URtoDF_Parity_Prun), cache_dir, 1, val_prun) != 0) {
        int depth = 0, done = 1;
        int i, j;
        for (i = 0; i < N_SLICE2 * N_URtoDF * N_PARITY / 2; i++) Slice_URtoDF_Parity_Prun[i] = -1;
        setPruning(Slice_URtoDF_Parity_Prun, 0, 0);
        while (done != N_SLICE2 * N_URtoDF * N_PARITY) {
            if (cancel != nullptr && cancel->load() != 0) return -2;
            for (i = 0; i < N_SLICE2 * N_URtoDF * N_PARITY; i++) {
                int parity = i % 2;
                int URtoDF = (i / 2) / N_SLICE2;
                int slice = (i / 2) % N_SLICE2;
                if (getPruning(Slice_URtoDF_Parity_Prun, i) == depth) {
                    for (j = 0; j < 18; j++) {
                        int newSlice;
                        int newURtoDF;
                        int newParity;
                        switch (j) {
                        case 3:
                        case 5:
                        case 6:
                        case 8:
                        case 12:
                        case 14:
                        case 15:
                        case 17:
                            continue;
                        default:
                            newSlice = FRtoBR_Move[slice][j];
                            newURtoDF = URtoDF_Move[URtoDF][j];
                            newParity = parityMove[parity][j];
                            if (getPruning(Slice_URtoDF_Parity_Prun,
                                           (N_SLICE2 * newURtoDF + newSlice) * 2 + newParity) == 0x0f) {
                                setPruning(Slice_URtoDF_Parity_Prun, (N_SLICE2 * newURtoDF + newSlice) * 2 + newParity,
                                           (signed char)(depth + 1));
                                done++;
                            }
                        }
                    }
                }
            }
            depth++;
        }
        dump_to_file((void*)Slice_URtoDF_Parity_Prun, sizeof(Slice_URtoDF_Parity_Prun), "Slice_URtoDF_Parity_Prun",
                     cache_dir, 1);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("Slice_Twist_Prun", (void*)Slice_Twist_Prun, sizeof(Slice_Twist_Prun), cache_dir, 1,
                           val_prun_twist) != 0) {
        int depth = 0, done = 1;
        int i, j;
        for (i = 0; i < N_SLICE1 * N_TWIST / 2 + 1; i++) Slice_Twist_Prun[i] = -1;
        setPruning(Slice_Twist_Prun, 0, 0);
        while (done != N_SLICE1 * N_TWIST) {
            if (cancel != nullptr && cancel->load() != 0) return -2;
            for (i = 0; i < N_SLICE1 * N_TWIST; i++) {
                int twist = i / N_SLICE1, slice = i % N_SLICE1;
                if (getPruning(Slice_Twist_Prun, i) == depth) {
                    for (j = 0; j < 18; j++) {
                        int newSlice = FRtoBR_Move[slice * 24][j] / 24;
                        int newTwist = twistMove[twist][j];
                        if (getPruning(Slice_Twist_Prun, N_SLICE1 * newTwist + newSlice) == 0x0f) {
                            setPruning(Slice_Twist_Prun, N_SLICE1 * newTwist + newSlice, (signed char)(depth + 1));
                            done++;
                        }
                    }
                }
            }
            depth++;
        }
        dump_to_file((void*)Slice_Twist_Prun, sizeof(Slice_Twist_Prun), "Slice_Twist_Prun", cache_dir, 1);
    }

    if (cancel != nullptr && cancel->load() != 0) return -2;
    if (check_cached_table("Slice_Flip_Prun", (void*)Slice_Flip_Prun, sizeof(Slice_Flip_Prun), cache_dir, 1,
                           val_prun) != 0) {
        int depth = 0, done = 1;
        int i, j;
        for (i = 0; i < N_SLICE1 * N_FLIP / 2; i++) Slice_Flip_Prun[i] = -1;
        setPruning(Slice_Flip_Prun, 0, 0);
        while (done != N_SLICE1 * N_FLIP) {
            if (cancel != nullptr && cancel->load() != 0) return -2;
            for (i = 0; i < N_SLICE1 * N_FLIP; i++) {
                int flip = i / N_SLICE1, slice = i % N_SLICE1;
                if (getPruning(Slice_Flip_Prun, i) == depth) {
                    for (j = 0; j < 18; j++) {
                        int newSlice = FRtoBR_Move[slice * 24][j] / 24;
                        int newFlip = flipMove[flip][j];
                        if (getPruning(Slice_Flip_Prun, N_SLICE1 * newFlip + newSlice) == 0x0f) {
                            setPruning(Slice_Flip_Prun, N_SLICE1 * newFlip + newSlice, (signed char)(depth + 1));
                            done++;
                        }
                    }
                }
            }
            depth++;
        }
        dump_to_file((void*)Slice_Flip_Prun, sizeof(Slice_Flip_Prun), "Slice_Flip_Prun", cache_dir, 1);
    }

    PRUNING_INITED = 1;
    return 0;
}

void setPruning(signed char* table, int index, signed char value) {
    if ((index & 1) == 0)
        table[index / 2] &= 0xf0 | value;
    else
        table[index / 2] &= 0x0f | (value << 4);
}

// Extract pruning value
signed char getPruning(signed char* table, int index) {
    signed char res;

    if ((index & 1) == 0)
        res = (table[index / 2] & 0x0f);
    else
        res = ((table[index / 2] >> 4) & 0x0f);

    return res;
}
