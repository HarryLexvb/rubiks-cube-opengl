#include "cubestate.h"

#include <cstring>
#include <new>

#include "cubiecube.h"
#include "facecube.h"
#include "core_memory.h"

namespace cube {
namespace {

// Solver move tables, copied ONCE (thread-safe static initialization).
// This way the animation and the controller share the solver's conventions without touching its mutable state.
const cubiecube_t* move_tables() {
    static const std::array<cubiecube_t, 6> copy = [] {
        std::array<cubiecube_t, 6> t;
        const cubiecube_t* source = get_moveCube();
        for (int i = 0; i < 6; ++i) t[i] = source[i];
        return t;
    }();
    return copy.data();
}

void to_cubiecube(const std::array<std::int8_t, 8>& cp, const std::array<std::int8_t, 8>& co,
                  const std::array<std::int8_t, 12>& ep, const std::array<std::int8_t, 12>& eo, cubiecube_t& c) {
    for (int i = 0; i < 8; ++i) {
        c.cp[i] = static_cast<corner_t>(cp[i]);
        c.co[i] = co[i];
    }
    for (int i = 0; i < 12; ++i) {
        c.ep[i] = static_cast<edge_t>(ep[i]);
        c.eo[i] = eo[i];
    }
}

}   // namespace

CubeState::CubeState() noexcept {
    for (int i = 0; i < 8; ++i) {
        cp_[i] = static_cast<std::int8_t>(i);
        co_[i] = 0;
    }
    for (int i = 0; i < 12; ++i) {
        ep_[i] = static_cast<std::int8_t>(i);
        eo_[i] = 0;
    }
}

void CubeState::apply(Move m) noexcept {
    cubiecube_t current;
    to_cubiecube(cp_, co_, ep_, eo_, current);
    cubiecube_t turn = move_tables()[static_cast<int>(m.face)];
    // current = current * turn, as many times as quarter turns. multiply() does not allocate memory.
    // The turn is copied because multiply() takes a non-const pointer (it does not modify it).
    for (int k = 0; k < m.quarters; ++k) multiply(&current, &turn);
    for (int i = 0; i < 8; ++i) {
        cp_[i] = static_cast<std::int8_t>(current.cp[i]);
        co_[i] = current.co[i];
    }
    for (int i = 0; i < 12; ++i) {
        ep_[i] = static_cast<std::int8_t>(current.ep[i]);
        eo_[i] = current.eo[i];
    }
    ++generation_;
}

bool CubeState::solved() const noexcept {
    for (int i = 0; i < 8; ++i)
        if (cp_[i] != i || co_[i] != 0) return false;
    for (int i = 0; i < 12; ++i)
        if (ep_[i] != i || eo_[i] != 0) return false;
    return true;
}

bool CubeState::legal() const noexcept {
    cubiecube_t c;
    to_cubiecube(cp_, co_, ep_, eo_, c);
    return verify(&c) == 0;
}

std::string CubeState::facelets() const {
    cubiecube_t c;
    to_cubiecube(cp_, co_, ep_, eo_, c);
    facecube_t* f = toFaceCube(&c);
    if (f == nullptr) throw std::bad_alloc();
    char text[55];
    to_String(f, text);
    cc_free(f);
    return std::string(text, 54);
}

std::optional<CubeState> CubeState::from_facelets(const std::string& facelets) {
    if (facelets.size() != 54) return std::nullopt;
    int counts[6] = {0, 0, 0, 0, 0, 0};
    for (char ch : facelets) {
        int k = -1;
        for (int i = 0; i < 6; ++i)
            if (ch == "URFDLB"[i]) k = i;
        if (k < 0) return std::nullopt;
        ++counts[k];
    }
    for (int n : counts)
        if (n != 9) return std::nullopt;

    std::string copy = facelets;   // get_facecube_fromstring takes char*
    facecube_t* f = get_facecube_fromstring(&copy[0]);
    if (f == nullptr) throw std::bad_alloc();
    cubiecube_t* c = toCubieCube(f);
    cc_free(f);
    if (c == nullptr) throw std::bad_alloc();

    std::optional<CubeState> result;
    try {
        if (verify(c) == 0) {
            CubeState e;
            for (int i = 0; i < 8; ++i) {
                e.cp_[i] = static_cast<std::int8_t>(c->cp[i]);
                e.co_[i] = c->co[i];
            }
            for (int i = 0; i < 12; ++i) {
                e.ep_[i] = static_cast<std::int8_t>(c->ep[i]);
                e.eo_[i] = c->eo[i];
            }
            // Reconstruction: facelets -> cubies -> facelets must give the same string
            if (e.facelets() == facelets) result = e;
        }
    } catch (...) {
        cc_free(c);   // facelets() may throw bad_alloc: the allocation is freed first
        throw;
    }
    cc_free(c);
    return result;
}

}   // namespace cube
