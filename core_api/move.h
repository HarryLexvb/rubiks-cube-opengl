#pragma once
// Typed cube moves. No OpenGL and no dependencies: used by the logical state, the solver, the controller
// and the animation. The text notation ("R", "R'", "R2") only exists at the boundary: it is parsed and serialized
// here, in a single implementation.
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace cube {

// The order is the solver's (U R F D L B): index = position in get_moveCube() and in the 54-facelet string.
enum class Face : std::uint8_t { U = 0, R = 1, F = 2, D = 3, L = 4, B = 5 };

constexpr char letter(Face f) { return "URFDLB"[static_cast<int>(f)]; }

struct Move {
    Face face = Face::U;
    std::uint8_t quarters = 1;   // 1 = clockwise quarter turn, 2 = half turn, 3 = counterclockwise quarter turn (R')

    constexpr Move() = default;
    // Validates: quarters outside 1..3 is not a move
    Move(Face f, int q) : face(f), quarters(static_cast<std::uint8_t>(q)) {
        if (q < 1 || q > 3) throw std::invalid_argument("Move: the quarter turns must be 1, 2 or 3");
    }

    // Strict parser: exactly one letter URFDLB optionally followed by ' or 2. Nothing else.
    static std::optional<Move> parse(std::string_view t) noexcept {
        if (t.empty() || t.size() > 2) return std::nullopt;
        int c = -1;
        for (int i = 0; i < 6; ++i)
            if (t[0] == "URFDLB"[i]) c = i;
        if (c < 0) return std::nullopt;
        int q = 1;
        if (t.size() == 2) {
            if (t[1] == '\'')
                q = 3;
            else if (t[1] == '2')
                q = 2;
            else
                return std::nullopt;
        }
        Move m;
        m.face = static_cast<Face>(c);
        m.quarters = static_cast<std::uint8_t>(q);
        return m;
    }

    std::string notation() const {
        std::string s(1, letter(face));
        if (quarters == 2)
            s += '2';
        else if (quarters == 3)
            s += '\'';
        return s;
    }

    constexpr Move inverse() const {
        Move m;
        m.face = face;
        m.quarters = static_cast<std::uint8_t>(4 - quarters);
        return m;
    }

    constexpr bool operator==(const Move& o) const { return face == o.face && quarters == o.quarters; }
    constexpr bool operator!=(const Move& o) const { return !(*this == o); }
};

// Whole sequence or nothing: if any text is not a move, no sequence is returned.
inline std::optional<std::vector<Move>> parse_sequence(const std::vector<std::string>& texts) {
    std::vector<Move> r;
    r.reserve(texts.size());
    for (const std::string& t : texts) {
        auto m = Move::parse(t);
        if (!m) return std::nullopt;
        r.push_back(*m);
    }
    return r;
}

inline std::vector<std::string> to_notation(const std::vector<Move>& moves) {
    std::vector<std::string> r;
    r.reserve(moves.size());
    for (const Move& m : moves) r.push_back(m.notation());
    return r;
}

}   // namespace cube
