#include "shader.h"

// Address of the variable (not of the literal): an inline variable must be a SINGLE one across the whole program
const char* const* shader_vertex_b() { return &vertexShaderSource; }
const char* const* shader_fragment_b() { return &fragmentShaderSource; }
