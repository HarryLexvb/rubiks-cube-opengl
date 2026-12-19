#ifndef EDGE_H
#define EDGE_H
// The names of the edge positions of the cube. Edge UR e.g., has an U(p) and R(ight) facelet.
enum edge_t : int { UR, UF, UL, UB, DR, DF, DL, DB, FR, FL, BL, BR };

inline constexpr int EDGE_COUNT = 12;
#endif
