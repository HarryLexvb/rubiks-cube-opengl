#ifndef CORNER_H
#define CORNER_H
// The names of the corner positions of the cube. Corner URF e.g., has an U(p), a R(ight) and a F(ront) facelet
typedef enum { URF, UFL, ULB, UBR, DFR, DLF, DBL, DRB } corner_t;

inline constexpr int CORNER_COUNT = 8;
#endif
