#include "solver_2x2.h"

#include <atomic>

namespace solver2x2 {

namespace {
std::atomic<bool>& ready_flag() {
    static std::atomic<bool> b(false);
    return b;
}
}   // namespace

State apply_move(const State& s, int m) {
    const int a = m / 3, quarters = m % 3 + 1;
    const cube_n::Mat M =
        cube_n::turn_matrix(a, (4 - quarters) % 4);   // clockwise seen from outside = -90 degrees around +axis
    State r = s;
    for (int p = 0; p < 8; ++p) {
        const cube_n::Vec v = vector_position(p);
        if (v[a] != 1) continue;   // only the positive outer layer
        const int np = index_position(cube_n::apply_matrix(M, v));
        cube_n::Vec d{0, 0, 0};
        d[s.axis[p]] = v[s.axis[p]];   // direction of the reference sticker: the position gives the sign
        r.piece[np] = s.piece[p];
        r.axis[np] = static_cast<std::uint8_t>(axis_of(cube_n::apply_matrix(M, d)));
    }
    return r;
}

int range_permutation(const State& s) {
    static const int fact[7] = {720, 120, 24, 6, 2, 1, 1};
    int r = 0;
    for (int i = 0; i < 7; ++i) {
        int c = 0;
        for (int j = i + 1; j < 7; ++j)
            if (s.piece[1 + j] < s.piece[1 + i]) ++c;
        r += c * fact[i];
    }
    return r;
}

void permutation_of_range(int range, State& s) {
    static const int fact[7] = {720, 120, 24, 6, 2, 1, 1};
    std::vector<int> spare = {1, 2, 3, 4, 5, 6, 7};
    for (int i = 0; i < 7; ++i) {
        const int c = range / fact[i];
        range %= fact[i];
        s.piece[1 + i] = static_cast<std::uint8_t>(spare[static_cast<std::size_t>(c)]);
        spare.erase(spare.begin() + c);
    }
    s.piece[0] = 0;
}

void orientation_of_code(int code, State& s) {
    for (int i = 0; i < 7; ++i) {
        s.axis[1 + i] = static_cast<std::uint8_t>(code % 3);
        code /= 3;
    }
    s.axis[0] = 2;
}

Table build_table() {
    Table t;
    t.movPerm.resize(static_cast<std::size_t>(PERMS) * MOVES);
    t.movOri.resize(static_cast<std::size_t>(ORIS) * MOVES);
    for (int r = 0; r < PERMS; ++r) {
        State s;
        permutation_of_range(r, s);
        for (int m = 0; m < MOVES; ++m)
            t.movPerm[static_cast<std::size_t>(r) * MOVES + m] =
                static_cast<std::uint16_t>(range_permutation(apply_move(s, m)));
    }
    for (int c = 0; c < ORIS; ++c) {
        State s;
        orientation_of_code(c, s);
        for (int m = 0; m < MOVES; ++m)
            t.movOri[static_cast<std::size_t>(c) * MOVES + m] =
                static_cast<std::uint16_t>(code_orientation(apply_move(s, m)));
    }
    t.depth.assign(static_cast<std::size_t>(PERMS) * ORIS, 255);
    const State solved;
    const std::uint32_t start = static_cast<std::uint32_t>(range_permutation(solved)) * ORIS +
                                static_cast<std::uint32_t>(code_orientation(solved));
    std::vector<std::uint32_t> queue;
    queue.reserve(3700000);
    queue.push_back(start);
    t.depth[start] = 0;
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const std::uint32_t idx = queue[i];
        const std::uint32_t perm = idx / ORIS, ori = idx % ORIS;
        const std::uint8_t d = t.depth[idx];
        ++t.perDepth[d < 16 ? d : 15];
        if (d > t.max) t.max = d;
        for (int m = 0; m < MOVES; ++m) {
            const std::uint32_t fresh =
                static_cast<std::uint32_t>(t.movPerm[perm * MOVES + static_cast<std::uint32_t>(m)]) * ORIS +
                t.movOri[ori * MOVES + static_cast<std::uint32_t>(m)];
            if (t.depth[fresh] != 255) continue;
            t.depth[fresh] = static_cast<std::uint8_t>(d + 1);
            queue.push_back(fresh);
        }
    }
    t.reached = queue.size();
    return t;
}

const Table& table() {
    static const Table t = [] {
        Table x = build_table();
        ready_flag().store(true);
        return x;
    }();
    return t;
}

std::optional<std::vector<cube_n::Turn>> solve(const cube_n::Cube& cube) {
    if (cube.n() != 2) return std::nullopt;
    const Table& t = table();
    // Orientation of the piece born at (-,-,-): its inverse is the rotation that normalizes the whole cube
    cube_n::Mat rp = cube_n::identity();
    bool found = false;
    for (const cube_n::Piece& p : cube.pieces())
        if (index_position(p.pos0) == 0) {
            rp = p.rot;
            found = true;
        }
    if (!found) return std::nullopt;
    const cube_n::Mat g = cube_n::transposed(rp);
    State s;
    std::array<bool, 8> busy{};
    for (const cube_n::Piece& p : cube.pieces()) {
        const int id = index_position(p.pos0);
        const int np = index_position(cube_n::apply_matrix(g, p.pos));
        if (busy[static_cast<std::size_t>(np)]) return std::nullopt;
        busy[static_cast<std::size_t>(np)] = true;
        cube_n::Vec ref{0, 0, p.pos0[2]};   // reference sticker: the one on the piece's original +-Z face
        s.piece[static_cast<std::size_t>(np)] = static_cast<std::uint8_t>(id);
        s.axis[static_cast<std::size_t>(np)] =
            static_cast<std::uint8_t>(axis_of(cube_n::apply_matrix(g, cube_n::apply_matrix(p.rot, ref))));
    }
    if (s.piece[0] != 0 || s.axis[0] != 2) return std::nullopt;
    std::uint32_t perm = static_cast<std::uint32_t>(range_permutation(s)),
                  ori = static_cast<std::uint32_t>(code_orientation(s));
    if (t.depth[perm * ORIS + ori] == 255) return std::nullopt;   // unreachable (disassembled cube)
    std::vector<cube_n::Turn> res;
    while (t.depth[perm * ORIS + ori] > 0) {
        const std::uint8_t d = t.depth[perm * ORIS + ori];
        int chosen = -1;
        for (int m = 0; m < MOVES && chosen < 0; ++m) {
            const std::uint32_t np = t.movPerm[perm * MOVES + static_cast<std::uint32_t>(m)];
            const std::uint32_t no = t.movOri[ori * MOVES + static_cast<std::uint32_t>(m)];
            if (t.depth[np * ORIS + no] == d - 1) {
                chosen = m;
                perm = np;
                ori = no;
            }
        }
        if (chosen < 0) return std::nullopt;   // cannot happen: breadth-first search guarantees a closer neighbor
        // Translation to the physical face: the normalized face +e_a is, on the real cube, the one facing rp * e_a
        const int a = chosen / 3, quarters = chosen % 3 + 1;
        cube_n::Vec e{0, 0, 0};
        e[static_cast<std::size_t>(a)] = 1;
        const cube_n::Vec dir = cube_n::apply_matrix(rp, e);
        const int axis = axis_of(dir);
        const bool positive = dir[static_cast<std::size_t>(axis)] > 0;
        res.push_back(cube_n::Turn{axis, positive ? 1 : 0, positive ? (4 - quarters) % 4 : quarters});
    }
    return res;
}

int code_orientation(const State& s) {
    int c = 0;
    for (int i = 6; i >= 0; --i) c = c * 3 + s.axis[1 + i];
    return c;
}

bool is_ready() { return ready_flag().load(); }

}   // namespace solver2x2
