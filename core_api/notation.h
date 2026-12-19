#pragma once
// Move notation -> facelet string.
#include <string>
#include <vector>

namespace cube {

// Facelet string (54 characters, order U R F D L B) of a solved cube after applying `moves`, each one written as a face
// letter (U R F D L B) with an optional ' (counterclockwise) or 2 (double). Invalid entries are ignored.
// May throw std::bad_alloc.
std::string to_cube_not(const std::vector<std::string>& moves);

}   // namespace cube
