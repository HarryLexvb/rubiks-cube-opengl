#ifndef CORNER_H
#define CORNER_H
// The names of the corner positions of the cube. Corner URF e.g., has an U(p), a R(ight) and a F(ront) facelet
enum corner_t : int { URF, UFL, ULB, UBR, DFR, DLF, DBL, DRB };

inline constexpr int CORNER_COUNT = 8;
#endif
