#pragma once
// Logical state of the cube, independent of OpenGL: discrete permutations and orientations of corners and edges.
// It is the source of truth for the controller, the animation (when each turn finishes) and the solver (snapshot).
// It uses the solver's move tables (get_moveCube), so the face and direction conventions are
// exactly the ones the solver expects.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "move.h"

namespace cube {

class CubeState {
public:
    CubeState() noexcept;   // solved cube

    // Validates 54 characters (order U R F D L B): 9 of each color and a reachable configuration. The facelet string
    // -> cubies -> facelets must reproduce the input (rejects swapped centers and impossible stickers).
    // std::nullopt if it is not valid. May throw std::bad_alloc.
    static std::optional<CubeState> from_facelets(const std::string& facelets);

    // Applies ONE move (the operation neither allocates memory nor throws). Increments generation() by exactly 1.
    void apply(Move m) noexcept;
    void apply(const std::vector<Move>& moves) noexcept {
        for (const Move& m : moves) apply(m);
    }

    bool solved() const noexcept;
    bool legal() const noexcept;    // reachable with legal turns (the solver's verify)
    std::string facelets() const;   // 54 characters U R F D L B; may throw std::bad_alloc

    // How many moves have been applied to this object (to detect stale snapshots and to test
    // that each turn modifies the state exactly once). It does not take part in equality.
    std::uint64_t generation() const noexcept { return generation_; }

    // Read access to the discrete representation (solver order: URF UFL ULB UBR DFR DLF DBL DRB; UR UF UL UB DR DF DL
    // DB FR FL BL BR)
    const std::array<std::int8_t, 8>& corners() const noexcept { return cp_; }
    const std::array<std::int8_t, 8>& corner_twist() const noexcept { return co_; }
    const std::array<std::int8_t, 12>& edges() const noexcept { return ep_; }
    const std::array<std::int8_t, 12>& edge_flip() const noexcept { return eo_; }

    bool operator==(const CubeState& o) const noexcept {
        return cp_ == o.cp_ && co_ == o.co_ && ep_ == o.ep_ && eo_ == o.eo_;
    }
    bool operator!=(const CubeState& o) const noexcept { return !(*this == o); }

private:
    std::array<std::int8_t, 8> cp_, co_;
    std::array<std::int8_t, 12> ep_, eo_;
    std::uint64_t generation_ = 0;
};

}   // namespace cube
