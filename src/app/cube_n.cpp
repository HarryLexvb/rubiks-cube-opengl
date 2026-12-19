#include "cube_n.h"

#include <cctype>
#include <sstream>

namespace cube_n {

void Cube::reset(int n) {
    n_ = n < MIN_SIZE ? MIN_SIZE : (n > MAX_SIZE ? MAX_SIZE : n);
    pieces_.clear();
    pieces_.reserve(static_cast<std::size_t>(n_) * n_ * n_);
    for (int z = 0; z < n_; ++z)
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                Piece p;
                p.pos0 = {coordinate(n_, x), coordinate(n_, y), coordinate(n_, z)};
                p.pos = p.pos0;
                for (int s = 0; s < 6; ++s) {
                    const Vec& nv = normal_of_slot(s);
                    for (int a = 0; a < 3; ++a)
                        if (nv[a] != 0 && p.pos0[a] == nv[a] * (n_ - 1)) p.color[s] = s;
                }
                pieces_.push_back(p);
            }
    ++version_;
}

std::vector<int> Cube::layerPieces(int axis, int layer) const {
    std::vector<int> r;
    const int c = coordinate(n_, layer);
    for (std::size_t i = 0; i < pieces_.size(); ++i)
        if (pieces_[i].pos[axis] == c) r.push_back(static_cast<int>(i));
    return r;
}

bool Cube::turn(const Turn& g) {
    if (!valid(g)) return false;
    const Mat m = turn_matrix(g.axis, g.quarters);
    const int c = coordinate(n_, g.layer);
    for (Piece& p : pieces_)
        if (p.pos[g.axis] == c) {
            p.pos = apply_matrix(m, p.pos);
            p.rot = product(m, p.rot);
        }
    ++version_;
    return true;
}

bool Cube::solved() const {
    int colorOfFace[6] = {-1, -1, -1, -1, -1, -1};
    for (const Piece& p : pieces_)
        for (int s = 0; s < 6; ++s) {
            if (p.color[s] < 0) continue;
            const int face = slot_of_normal(apply_matrix(p.rot, normal_of_slot(s)));
            if (face < 0) return false;
            if (colorOfFace[face] < 0)
                colorOfFace[face] = p.color[s];
            else if (colorOfFace[face] != p.color[s])
                return false;
        }
    return true;
}

bool Cube::operator==(const Cube& o) const {
    if (n_ != o.n_) return false;
    for (std::size_t i = 0; i < pieces_.size(); ++i)
        if (pieces_[i].pos != o.pieces_[i].pos || pieces_[i].rot != o.pieces_[i].rot) return false;
    return true;
}

bool face_of_letter(char c, int& axis, int& sign) {
    switch (c) {
    case 'F':
        axis = 0;
        sign = 1;
        return true;
    case 'B':
        axis = 0;
        sign = -1;
        return true;
    case 'R':
        axis = 1;
        sign = 1;
        return true;
    case 'L':
        axis = 1;
        sign = -1;
        return true;
    case 'U':
        axis = 2;
        sign = 1;
        return true;
    case 'D':
        axis = 2;
        sign = -1;
        return true;
    default:
        return false;
    }
}

std::optional<Turn> turn_of_token(int n, const std::string& t) {
    std::size_t i = 0;
    int k = 1;
    if (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
        k = 0;
        while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
            k = k * 10 + (t[i] - '0');
            if (k > 99) return std::nullopt;
            ++i;
        }
    }
    if (i >= t.size()) return std::nullopt;
    int axis = 0, sign = 1;
    if (!face_of_letter(t[i], axis, sign)) return std::nullopt;
    ++i;
    if (k < 1 || k > n) return std::nullopt;
    int quarters = sign > 0 ? 3 : 1;   // clockwise
    if (i < t.size()) {
        if (t[i] == '\'')
            quarters = 4 - quarters;
        else if (t[i] == '2')
            quarters = 2;
        else
            return std::nullopt;
        ++i;
    }
    if (i != t.size()) return std::nullopt;
    return Turn{axis, sign > 0 ? n - k : k - 1, quarters};
}

std::optional<std::vector<Turn>> parse_notation(int n, const std::string& text) {
    std::istringstream in(text);
    std::vector<Turn> r;
    for (std::string t; in >> t;) {
        const std::optional<Turn> g = turn_of_token(n, t);
        if (!g) return std::nullopt;
        r.push_back(*g);
    }
    if (r.empty()) return std::nullopt;
    return r;
}

std::string to_notation(int n, const Turn& g) {
    static const char positive[3] = {'F', 'R', 'U'};
    static const char negative[3] = {'B', 'L', 'D'};
    const bool isNegative = (g.layer == 0 && n > 1);
    const int k = isNegative ? 1 : n - g.layer;
    std::string s;
    if (k > 1) s += std::to_string(k);
    s += isNegative ? negative[g.axis] : positive[g.axis];
    const int clockwise = isNegative ? 1 : 3;
    if (g.quarters == 2)
        s += '2';
    else if (g.quarters != clockwise)
        s += '\'';
    return s;
}

std::vector<Turn> random_scramble(int n, int amount, std::mt19937& gen) {
    std::vector<Turn> r;
    std::uniform_int_distribution<int> axisD(0, 2), layerD(0, n - 1), quartersD(1, 3);
    while (static_cast<int>(r.size()) < amount) {
        Turn g{axisD(gen), layerD(gen), quartersD(gen)};
        if (!r.empty() && r.back().axis == g.axis && r.back().layer == g.layer) continue;
        r.push_back(g);
    }
    return r;
}

}   // namespace cube_n
