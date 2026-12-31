// Internal: facelet-array model (6 faces x 3 x 3 colors, order U R F D L B) used to derive the facelet string of a
// move sequence. Not part of the public API (see core_api/notation.h for to_cube_not).
#pragma once
#include <string>
#include <vector>

namespace cube::detail {

void fill_face(char* face, char color);
void solved_facelets(char R[6][3][3]);
// Applies moves written in face notation (U R F D L B, optional ' or 2). Invalid entries are ignored.
void moving(char R[6][3][3], const std::vector<std::string>& moves);
// 54 characters in solver order; read-only (the D face is traversed reversed without modifying the array).
std::string encode(const char R[6][3][3]);

}   // namespace cube::detail
