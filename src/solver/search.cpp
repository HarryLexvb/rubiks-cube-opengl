#include "core_memory.h"
#include <cstring>
#include <ctime>
#include <cstdlib>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include "search.h"
#include "color.h"
#include "facecube.h"
#include "coordcube.h"

#ifdef CUBECORE_TESTING
std::atomic<int> search_test_phase2_entries(0);
std::atomic<int> search_test_phase2_cancellations(0);
std::atomic<int>* search_test_cancel_on_entering_phase2 = nullptr;
#endif

static long long now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Returns 1 if time ran out. It queries the clock once every 1024 calls so as not to slow down the search.
static int expired(search_t* search) {
    if (search->timed_out) return 1;
    if ((++search->ticks & 1023u) == 0) {
        if (search->cancel != nullptr && search->cancel->load(std::memory_order_relaxed) != 0) {
            search->cancelled = 1;   // cancellation: distinguished from an expired deadline
#ifdef CUBECORE_TESTING
            if (search->phase == 2) ++search_test_phase2_cancellations;
#endif
            search->timed_out = 1;   // same exit path of the search
        } else if (now_ms() > search->deadline_ms) {
            search->timed_out = 1;
        }
    }
    return search->timed_out;
}

char* solutionToString(search_t* search, int length, int depthPhase1) {
    char* s = (char*)cc_calloc((size_t)length * 3 + 5, 1);
    int cur = 0, i;
    if (s == nullptr) return nullptr;
    for (i = 0; i < length; i++) {
        switch (search->ax[i]) {
        case 0:
            s[cur++] = 'U';
            break;
        case 1:
            s[cur++] = 'R';
            break;
        case 2:
            s[cur++] = 'F';
            break;
        case 3:
            s[cur++] = 'D';
            break;
        case 4:
            s[cur++] = 'L';
            break;
        case 5:
            s[cur++] = 'B';
            break;
        }
        switch (search->po[i]) {
        case 1:
            s[cur++] = ' ';
            break;
        case 2:
            s[cur++] = '2';
            s[cur++] = ' ';
            break;
        case 3:
            s[cur++] = '\'';
            s[cur++] = ' ';
            break;
        }
        if (i == depthPhase1 - 1) {
            s[cur++] = '.';
            s[cur++] = ' ';
        }
    }
    return s;
}

char* solution(char* facelets, int maxDepth, long timeOut, int useSeparator, const char* cache_dir) {
    int status = SOLUTION_OK;
    if (PRUNING_INITED == 0 && initPruning(cache_dir) != 0) return nullptr;
    return solution_ex(facelets, maxDepth, timeOut, useSeparator, cache_dir, &status);
}

char* solution_ex(char* facelets, int maxDepth, long timeOut, int useSeparator, const char* /*cache_dir*/, int* status,
                  const std::atomic<int>* cancel) {
    int status_local = SOLUTION_OK;
    search_t* search;
    facecube_t* fc;
    cubiecube_t* cc;
    coordcube_t* c;

    int s, i;
    int mv, n;
    int busy;
    int depthPhase1;
    // +++++++++++++++++++++check for wrong input +++++++++++++++++++++++++++++
    int count[6] = {0};

    if (status == nullptr) status = &status_local;
    *status = SOLUTION_OK;
    // the arrays of search_t have 31 positions: limiting the depth avoids overflowing them
    if (facelets == nullptr || maxDepth < 1) {
        *status = SOLUTION_INVALID;
        return nullptr;
    }
    if (maxDepth > 28) maxDepth = 28;

    // solution_ex() does not load tables: doing it here would write shared data while other searches read them
    if (PRUNING_INITED == 0) {
        *status = SOLUTION_NOT_READY;
        return nullptr;
    }

    search = (search_t*)cc_calloc(1, sizeof(search_t));
    if (search == nullptr) {
        *status = SOLUTION_MEMORY;
        return nullptr;
    }

    for (i = 0; i < 54; i++) switch (facelets[i]) {
        case 'U':
            count[U]++;
            break;
        case 'R':
            count[R]++;
            break;
        case 'F':
            count[F]++;
            break;
        case 'D':
            count[D]++;
            break;
        case 'L':
            count[L]++;
            break;
        case 'B':
            count[B]++;
            break;
        }

    for (i = 0; i < 6; i++)
        if (count[i] != 9) {
            cc_free(search);
            *status = SOLUTION_INVALID;
            return nullptr;
        }

    fc = get_facecube_fromstring(facelets);
    cc = (fc != nullptr) ? toCubieCube(fc) : nullptr;
    if (fc == nullptr || cc == nullptr) {
        cc_free(search);
        cc_free((void*)fc);
        cc_free((void*)cc);
        *status = SOLUTION_MEMORY;
        return nullptr;
    }

    // Two-step validation. 1) verify() checks the cubie (edges, corners, twists, parity) before
    // any table is indexed with it. 2) The cubie is converted back into facelets and must reproduce the input
    // exactly: the facelets -> cubie conversion discards the centers and the U/D sign of the corners, so
    // without this comparison impossible configurations would be accepted.
    s = verify(cc);
    if (s == 0) {
        facecube_t* rebuilt = toFaceCube(cc);   // cubie already verified: all its indices are valid
        char text[FACELET_COUNT + 1];
        if (rebuilt == nullptr) {
            cc_free(search);
            cc_free((void*)fc);
            cc_free((void*)cc);
            *status = SOLUTION_MEMORY;
            return nullptr;
        }
        to_String(rebuilt, text);
        cc_free((void*)rebuilt);
        if (memcmp(text, facelets, FACELET_COUNT) != 0) s = -7;   // the input is not a reachable cube
    }
    if (s != 0) {
        cc_free(search);
        cc_free((void*)fc);
        cc_free((void*)cc);
        *status = SOLUTION_INVALID;
        return nullptr;
    }

    // +++++++++++++++++++++++ initialization +++++++++++++++++++++++++++++++++
    c = get_coordcube(cc);
    if (c == nullptr) {
        cc_free(search);
        cc_free((void*)fc);
        cc_free((void*)cc);
        *status = SOLUTION_MEMORY;
        return nullptr;
    }

    search->po[0] = 0;
    search->ax[0] = 0;
    search->flip[0] = c->flip;
    search->twist[0] = c->twist;
    search->parity[0] = c->parity;
    search->slice[0] = c->FRtoBR / 24;
    search->URFtoDLF[0] = c->URFtoDLF;
    search->FRtoBR[0] = c->FRtoBR;
    search->URtoUL[0] = c->URtoUL;
    search->UBtoDF[0] = c->UBtoDF;

    search->minDistPhase1[1] = 1;   // else failure for depth=1, n=0
    mv = 0;
    n = 0;
    busy = 0;
    depthPhase1 = 1;

    search->deadline_ms = now_ms() + timeOut * 1000LL;
    search->timed_out = 0;
    search->ticks = 0;
    search->cancel = cancel;
    search->cancelled = 0;
    search->phase = 1;

    // +++++++++++++++++++ Main loop ++++++++++++++++++++++++++++++++++++++++++
    do {
        do {
            if ((depthPhase1 - n > search->minDistPhase1[n + 1]) && !busy) {

                if (search->ax[n] == 0 || search->ax[n] == 3)   // Initialize next move
                    search->ax[++n] = 1;
                else
                    search->ax[++n] = 0;
                search->po[n] = 1;
            } else if (++search->po[n] > 3) {
                do {   // increment axis
                    if (++search->ax[n] > 5) {

                        if (expired(search)) {   // the clock is already queried inside expired() once every 1024 calls
                            *status =
                                search->cancelled ? SOLUTION_CANCELLED : SOLUTION_TIMEOUT;   // before freeing 'search'
                            cc_free(search);
                            cc_free((void*)fc);
                            cc_free((void*)cc);
                            cc_free((void*)c);
                            return nullptr;
                        }

                        if (n == 0) {
                            if (depthPhase1 >= maxDepth) {
                                cc_free(search);
                                cc_free((void*)fc);
                                cc_free((void*)cc);
                                cc_free((void*)c);
                                *status = SOLUTION_DEPTH;
                                return nullptr;
                            } else {
                                depthPhase1++;
                                search->ax[n] = 0;
                                search->po[n] = 1;
                                busy = 0;
                                break;
                            }
                        } else {
                            n--;
                            busy = 1;
                            break;
                        }

                    } else {
                        search->po[n] = 1;
                        busy = 0;
                    }
                } while (n != 0 && (search->ax[n - 1] == search->ax[n] || search->ax[n - 1] - 3 == search->ax[n]));
            } else
                busy = 0;
        } while (busy);

        // Time limit also inside the search (not only when changing axis)
        if (expired(search)) {
            *status = search->cancelled ? SOLUTION_CANCELLED : SOLUTION_TIMEOUT;   // before freeing 'search'
            cc_free(search);
            cc_free((void*)fc);
            cc_free((void*)cc);
            cc_free((void*)c);
            return nullptr;
        }

        // +++++++++++++ compute new coordinates and new minDistPhase1 ++++++++++
        // if minDistPhase1 =0, the H subgroup is reached
        mv = 3 * search->ax[n] + search->po[n] - 1;
        search->flip[n + 1] = flipMove[search->flip[n]][mv];
        search->twist[n + 1] = twistMove[search->twist[n]][mv];
        search->slice[n + 1] = FRtoBR_Move[search->slice[n] * 24][mv] / 24;
        search->minDistPhase1[n + 1] =
            std::max(getPruning(Slice_Flip_Prun, N_SLICE1 * search->flip[n + 1] + search->slice[n + 1]),
                     getPruning(Slice_Twist_Prun, N_SLICE1 * search->twist[n + 1] + search->slice[n + 1]));
        // ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
        // System.out.format("%d %d\n", n, depthPhase1);
        if (search->minDistPhase1[n + 1] == 0 && n >= depthPhase1 - 5) {
            search->minDistPhase1[n + 1] = 10;   // instead of 10 any value >5 is possible
            if (n == depthPhase1 - 1 && (s = totalDepth(search, depthPhase1, maxDepth)) >= 0) {
                if (s == depthPhase1 || (search->ax[depthPhase1 - 1] != search->ax[depthPhase1] &&
                                         search->ax[depthPhase1 - 1] != search->ax[depthPhase1] + 3)) {
                    char* res;
                    cc_free((void*)fc);
                    cc_free((void*)cc);
                    cc_free((void*)c);
                    if (useSeparator) {
                        res = solutionToString(search, s, depthPhase1);
                    } else {
                        res = solutionToString(search, s, -1);
                    }
                    cc_free((void*)search);
                    if (res == nullptr) *status = SOLUTION_MEMORY;
                    return res;
                }
            }
        }
    } while (true);
}

int totalDepth(search_t* search, int depthPhase1, int maxDepth) {
    int mv = 0, d1 = 0, d2 = 0, i;
    int maxDepthPhase2 = std::min(10, maxDepth - depthPhase1);   // Allow only max 10 moves in phase2
    int depthPhase2;
    int n;
    int busy;
    for (i = 0; i < depthPhase1; i++) {
        mv = 3 * search->ax[i] + search->po[i] - 1;
        // System.out.format("%d %d %d %d\n", i, mv, ax[i], po[i]);
        search->URFtoDLF[i + 1] = URFtoDLF_Move[search->URFtoDLF[i]][mv];
        search->FRtoBR[i + 1] = FRtoBR_Move[search->FRtoBR[i]][mv];
        search->parity[i + 1] = parityMove[search->parity[i]][mv];
    }

    if ((d1 = getPruning(Slice_URFtoDLF_Parity_Prun,
                         (N_SLICE2 * search->URFtoDLF[depthPhase1] + search->FRtoBR[depthPhase1]) * 2 +
                             search->parity[depthPhase1])) > maxDepthPhase2)
        return -1;

    for (i = 0; i < depthPhase1; i++) {
        mv = 3 * search->ax[i] + search->po[i] - 1;
        search->URtoUL[i + 1] = URtoUL_Move[search->URtoUL[i]][mv];
        search->UBtoDF[i + 1] = UBtoDF_Move[search->UBtoDF[i]][mv];
    }
    search->URtoDF[depthPhase1] = MergeURtoULandUBtoDF[search->URtoUL[depthPhase1]][search->UBtoDF[depthPhase1]];

    if ((d2 = getPruning(Slice_URtoDF_Parity_Prun,
                         (N_SLICE2 * search->URtoDF[depthPhase1] + search->FRtoBR[depthPhase1]) * 2 +
                             search->parity[depthPhase1])) > maxDepthPhase2)
        return -1;

    if ((search->minDistPhase2[depthPhase1] = std::max(d1, d2)) == 0)   // already solved
        return depthPhase1;

    // now set up search

    depthPhase2 = 1;
    n = depthPhase1;
    busy = 0;
    search->po[depthPhase1] = 0;
    search->ax[depthPhase1] = 0;
    search->minDistPhase2[n + 1] = 1;   // else failure for depthPhase2=1, n=0
    // +++++++++++++++++++ end initialization +++++++++++++++++++++++++++++++++
    struct InPhase2 {   // marks phase 2 while this loop lasts (all exits restore it)
        search_t* s;
        explicit InPhase2(search_t* p) : s(p) { s->phase = 2; }
        ~InPhase2() { s->phase = 1; }
    } inPhase2(search);
#ifdef CUBECORE_TESTING
    ++search_test_phase2_entries;
    if (search_test_cancel_on_entering_phase2 != nullptr) search_test_cancel_on_entering_phase2->store(1);
#endif
    do {
        if (expired(search)) return -1;   // phase 2: the caller detects search->timed_out and aborts
        do {
            if ((depthPhase1 + depthPhase2 - n > search->minDistPhase2[n + 1]) && !busy) {

                if (search->ax[n] == 0 || search->ax[n] == 3)   // Initialize next move
                {
                    search->ax[++n] = 1;
                    search->po[n] = 2;
                } else {
                    search->ax[++n] = 0;
                    search->po[n] = 1;
                }
            } else if ((search->ax[n] == 0 || search->ax[n] == 3) ? (++search->po[n] > 3)
                                                                  : ((search->po[n] = search->po[n] + 2) > 3)) {
                do {   // increment axis
                    if (++search->ax[n] > 5) {
                        if (n == depthPhase1) {
                            if (depthPhase2 >= maxDepthPhase2)
                                return -1;
                            else {
                                depthPhase2++;
                                search->ax[n] = 0;
                                search->po[n] = 1;
                                busy = 0;
                                break;
                            }
                        } else {
                            n--;
                            busy = 1;
                            break;
                        }

                    } else {
                        if (search->ax[n] == 0 || search->ax[n] == 3)
                            search->po[n] = 1;
                        else
                            search->po[n] = 2;
                        busy = 0;
                    }
                } while (n != depthPhase1 &&
                         (search->ax[n - 1] == search->ax[n] || search->ax[n - 1] - 3 == search->ax[n]));
            } else
                busy = 0;
        } while (busy);
        // +++++++++++++ compute new coordinates and new minDist ++++++++++
        mv = 3 * search->ax[n] + search->po[n] - 1;

        search->URFtoDLF[n + 1] = URFtoDLF_Move[search->URFtoDLF[n]][mv];
        search->FRtoBR[n + 1] = FRtoBR_Move[search->FRtoBR[n]][mv];
        search->parity[n + 1] = parityMove[search->parity[n]][mv];
        search->URtoDF[n + 1] = URtoDF_Move[search->URtoDF[n]][mv];

        search->minDistPhase2[n + 1] = std::max(
            getPruning(Slice_URtoDF_Parity_Prun,
                       (N_SLICE2 * search->URtoDF[n + 1] + search->FRtoBR[n + 1]) * 2 + search->parity[n + 1]),
            getPruning(Slice_URFtoDLF_Parity_Prun,
                       (N_SLICE2 * search->URFtoDLF[n + 1] + search->FRtoBR[n + 1]) * 2 + search->parity[n + 1]));
        // ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

    } while (search->minDistPhase2[n + 1] != 0);
    return depthPhase1 + depthPhase2;
}

void patternize(char* facelets, char* pattern, char* patternized) {
    facecube_t* fc;
    facecube_t* start_fc = get_facecube_fromstring(facelets);
    facecube_t* pattern_fc = get_facecube_fromstring(pattern);
    cubiecube_t* start_cc = start_fc ? toCubieCube(start_fc) : nullptr;
    cubiecube_t* pattern_cc = pattern_fc ? toCubieCube(pattern_fc) : nullptr;
    cubiecube_t* inv_pattern_cc = get_cubiecube();
    fc = nullptr;
    patternized[0] = 0;   // empty output if something fails
    if (start_fc && pattern_fc && start_cc && pattern_cc && inv_pattern_cc) {
        invCubieCube(pattern_cc, inv_pattern_cc);
        multiply(inv_pattern_cc, start_cc);
        fc = toFaceCube(inv_pattern_cc);
        if (fc) to_String(fc, patternized);
    }
    cc_free(start_fc);
    cc_free(pattern_fc);
    cc_free(start_cc);
    cc_free(pattern_cc);
    cc_free(inv_pattern_cc);
    cc_free(fc);
}
