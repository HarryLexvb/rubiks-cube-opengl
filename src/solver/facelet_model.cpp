// Facelet-array model used by the tests and by to_cube_not(): applies face turns to a 6x3x3 array of colors. Internal.
#include "facelet_model.h"

#include <string>

namespace cube::detail {

void fill_face(char* face, char color) {
    for (int i = 0; i < 9; ++i) face[i] = color;
}

void solved_facelets(char R[6][3][3]) {
    const char colors[6] = {'U', 'R', 'F', 'D', 'L', 'B'};
    for (int f = 0; f < 6; ++f) fill_face(R[f][0], colors[f]);
}

namespace {
void turnU(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[0][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[1][0][2]);
    temp_edges.push_back(R[1][0][1]);
    temp_edges.push_back(R[1][0][0]);
    temp_edges.push_back(R[2][0][2]);
    temp_edges.push_back(R[2][0][1]);
    temp_edges.push_back(R[2][0][0]);
    temp_edges.push_back(R[4][0][2]);
    temp_edges.push_back(R[4][0][1]);
    temp_edges.push_back(R[4][0][0]);
    temp_edges.push_back(R[5][0][2]);
    temp_edges.push_back(R[5][0][1]);
    temp_edges.push_back(R[5][0][0]);
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[0][0][0] = Rtemp[2][0];
        R[0][0][1] = Rtemp[1][0];
        R[0][0][2] = Rtemp[0][0];
        R[0][1][0] = Rtemp[2][1];
        R[0][1][1] = Rtemp[1][1];
        R[0][1][2] = Rtemp[0][1];
        R[0][2][0] = Rtemp[2][2];
        R[0][2][1] = Rtemp[1][2];
        R[0][2][2] = Rtemp[0][2];
        R[1][0][2] = temp_edges[9];
        R[1][0][1] = temp_edges[10];
        R[1][0][0] = temp_edges[11];
        R[2][0][2] = temp_edges[0];
        R[2][0][1] = temp_edges[1];
        R[2][0][0] = temp_edges[2];
        R[4][0][2] = temp_edges[3];
        R[4][0][1] = temp_edges[4];
        R[4][0][0] = temp_edges[5];
        R[5][0][2] = temp_edges[6];
        R[5][0][1] = temp_edges[7];
        R[5][0][0] = temp_edges[8];
    } else {   // counter
        R[0][0][0] = Rtemp[0][2];
        R[0][0][1] = Rtemp[1][2];
        R[0][0][2] = Rtemp[2][2];
        R[0][1][0] = Rtemp[0][1];
        R[0][1][1] = Rtemp[1][1];
        R[0][1][2] = Rtemp[2][1];
        R[0][2][0] = Rtemp[0][0];
        R[0][2][1] = Rtemp[1][0];
        R[0][2][2] = Rtemp[2][0];
        R[1][0][2] = temp_edges[3];
        R[1][0][1] = temp_edges[4];
        R[1][0][0] = temp_edges[5];
        R[2][0][2] = temp_edges[6];
        R[2][0][1] = temp_edges[7];
        R[2][0][0] = temp_edges[8];
        R[4][0][2] = temp_edges[9];
        R[4][0][1] = temp_edges[10];
        R[4][0][0] = temp_edges[11];
        R[5][0][2] = temp_edges[12];
        R[5][0][1] = temp_edges[13];
        R[5][0][0] = temp_edges[14];
    }
}
void turnR(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[1][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[2][2][2]);   //
    temp_edges.push_back(R[2][1][2]);   //
    temp_edges.push_back(R[2][0][2]);   //
    temp_edges.push_back(R[0][2][2]);   //
    temp_edges.push_back(R[0][1][2]);   //
    temp_edges.push_back(R[0][0][2]);   //
    temp_edges.push_back(R[5][0][0]);   //
    temp_edges.push_back(R[5][1][0]);   //
    temp_edges.push_back(R[5][2][0]);   //
    temp_edges.push_back(R[3][0][0]);   //
    temp_edges.push_back(R[3][1][0]);   //
    temp_edges.push_back(R[3][2][0]);   //
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[1][0][0] = Rtemp[2][0];
        R[1][0][1] = Rtemp[1][0];
        R[1][0][2] = Rtemp[0][0];
        R[1][1][0] = Rtemp[2][1];
        R[1][1][1] = Rtemp[1][1];
        R[1][1][2] = Rtemp[0][1];
        R[1][2][0] = Rtemp[2][2];
        R[1][2][1] = Rtemp[1][2];
        R[1][2][2] = Rtemp[0][2];
        R[2][2][2] = temp_edges[9];    //
        R[2][1][2] = temp_edges[10];   //
        R[2][0][2] = temp_edges[11];   //
        R[0][2][2] = temp_edges[0];    //
        R[0][1][2] = temp_edges[1];    //
        R[0][0][2] = temp_edges[2];    //
        R[5][0][0] = temp_edges[3];    //
        R[5][1][0] = temp_edges[4];    //
        R[5][2][0] = temp_edges[5];    //
        R[3][0][0] = temp_edges[6];    //
        R[3][1][0] = temp_edges[7];    //
        R[3][2][0] = temp_edges[8];    //
    } else {                           // counter
        R[1][0][0] = Rtemp[0][2];
        R[1][0][1] = Rtemp[1][2];
        R[1][0][2] = Rtemp[2][2];
        R[1][1][0] = Rtemp[0][1];
        R[1][1][1] = Rtemp[1][1];
        R[1][1][2] = Rtemp[2][1];
        R[1][2][0] = Rtemp[0][0];
        R[1][2][1] = Rtemp[1][0];
        R[1][2][2] = Rtemp[2][0];
        R[2][2][2] = temp_edges[3];    //
        R[2][1][2] = temp_edges[4];    //
        R[2][0][2] = temp_edges[5];    //
        R[0][2][2] = temp_edges[6];    //
        R[0][1][2] = temp_edges[7];    //
        R[0][0][2] = temp_edges[8];    //
        R[5][0][0] = temp_edges[9];    //
        R[5][1][0] = temp_edges[10];   //
        R[5][2][0] = temp_edges[11];   //
        R[3][0][0] = temp_edges[12];   //
        R[3][1][0] = temp_edges[13];   //
        R[3][2][0] = temp_edges[14];   //
    }
}
void turnF(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[2][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[4][2][2]);   //*
    temp_edges.push_back(R[4][1][2]);   //*
    temp_edges.push_back(R[4][0][2]);   //*
    temp_edges.push_back(R[0][2][0]);   //*
    temp_edges.push_back(R[0][2][1]);   //*
    temp_edges.push_back(R[0][2][2]);   //*
    temp_edges.push_back(R[1][0][0]);   //*
    temp_edges.push_back(R[1][1][0]);   //*
    temp_edges.push_back(R[1][2][0]);   //*
    temp_edges.push_back(R[3][2][0]);   //*
    temp_edges.push_back(R[3][2][1]);   //*
    temp_edges.push_back(R[3][2][2]);   //*
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[2][0][0] = Rtemp[2][0];
        R[2][0][1] = Rtemp[1][0];
        R[2][0][2] = Rtemp[0][0];
        R[2][1][0] = Rtemp[2][1];
        R[2][1][1] = Rtemp[1][1];
        R[2][1][2] = Rtemp[0][1];
        R[2][2][0] = Rtemp[2][2];
        R[2][2][1] = Rtemp[1][2];
        R[2][2][2] = Rtemp[0][2];
        R[4][2][2] = temp_edges[9];    //*
        R[4][1][2] = temp_edges[10];   //*
        R[4][0][2] = temp_edges[11];   //*
        R[0][2][0] = temp_edges[0];    //*
        R[0][2][1] = temp_edges[1];    //*
        R[0][2][2] = temp_edges[2];    //*
        R[1][0][0] = temp_edges[3];    //*
        R[1][1][0] = temp_edges[4];    //*
        R[1][2][0] = temp_edges[5];    //*
        R[3][2][0] = temp_edges[6];    //*
        R[3][2][1] = temp_edges[7];    //*
        R[3][2][2] = temp_edges[8];    //*
    } else {                           // counter
        R[2][0][0] = Rtemp[0][2];
        R[2][0][1] = Rtemp[1][2];
        R[2][0][2] = Rtemp[2][2];
        R[2][1][0] = Rtemp[0][1];
        R[2][1][1] = Rtemp[1][1];
        R[2][1][2] = Rtemp[2][1];
        R[2][2][0] = Rtemp[0][0];
        R[2][2][1] = Rtemp[1][0];
        R[2][2][2] = Rtemp[2][0];
        R[4][2][2] = temp_edges[3];    //*
        R[4][1][2] = temp_edges[4];    //*
        R[4][0][2] = temp_edges[5];    //*
        R[0][2][0] = temp_edges[6];    //*
        R[0][2][1] = temp_edges[7];    //*
        R[0][2][2] = temp_edges[8];    //*
        R[1][0][0] = temp_edges[9];    //*
        R[1][1][0] = temp_edges[10];   //*
        R[1][2][0] = temp_edges[11];   //*
        R[3][2][0] = temp_edges[12];   //*
        R[3][2][1] = temp_edges[13];   //*
        R[3][2][2] = temp_edges[14];   //*
    }
}
void turnD(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[3][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[1][2][2]);
    temp_edges.push_back(R[1][2][1]);
    temp_edges.push_back(R[1][2][0]);
    temp_edges.push_back(R[2][2][2]);
    temp_edges.push_back(R[2][2][1]);
    temp_edges.push_back(R[2][2][0]);
    temp_edges.push_back(R[4][2][2]);
    temp_edges.push_back(R[4][2][1]);
    temp_edges.push_back(R[4][2][0]);
    temp_edges.push_back(R[5][2][2]);
    temp_edges.push_back(R[5][2][1]);
    temp_edges.push_back(R[5][2][0]);
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[3][0][0] = Rtemp[2][0];
        R[3][0][1] = Rtemp[1][0];
        R[3][0][2] = Rtemp[0][0];
        R[3][1][0] = Rtemp[2][1];
        R[3][1][1] = Rtemp[1][1];
        R[3][1][2] = Rtemp[0][1];
        R[3][2][0] = Rtemp[2][2];
        R[3][2][1] = Rtemp[1][2];
        R[3][2][2] = Rtemp[0][2];
        R[1][2][2] = temp_edges[3];
        R[1][2][1] = temp_edges[4];
        R[1][2][0] = temp_edges[5];
        R[2][2][2] = temp_edges[6];
        R[2][2][1] = temp_edges[7];
        R[2][2][0] = temp_edges[8];
        R[4][2][2] = temp_edges[9];
        R[4][2][1] = temp_edges[10];
        R[4][2][0] = temp_edges[11];
        R[5][2][2] = temp_edges[12];
        R[5][2][1] = temp_edges[13];
        R[5][2][0] = temp_edges[14];
    } else {   // counter
        R[3][0][0] = Rtemp[0][2];
        R[3][0][1] = Rtemp[1][2];
        R[3][0][2] = Rtemp[2][2];
        R[3][1][0] = Rtemp[0][1];
        R[3][1][1] = Rtemp[1][1];
        R[3][1][2] = Rtemp[2][1];
        R[3][2][0] = Rtemp[0][0];
        R[3][2][1] = Rtemp[1][0];
        R[3][2][2] = Rtemp[2][0];
        R[1][2][2] = temp_edges[9];
        R[1][2][1] = temp_edges[10];
        R[1][2][0] = temp_edges[11];
        R[2][2][2] = temp_edges[0];
        R[2][2][1] = temp_edges[1];
        R[2][2][0] = temp_edges[2];
        R[4][2][2] = temp_edges[3];
        R[4][2][1] = temp_edges[4];
        R[4][2][0] = temp_edges[5];
        R[5][2][2] = temp_edges[6];
        R[5][2][1] = temp_edges[7];
        R[5][2][0] = temp_edges[8];
    }
}
void turnL(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[4][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[2][2][0]);   //
    temp_edges.push_back(R[2][1][0]);   //
    temp_edges.push_back(R[2][0][0]);   //
    temp_edges.push_back(R[0][2][0]);   //
    temp_edges.push_back(R[0][1][0]);   //
    temp_edges.push_back(R[0][0][0]);   //
    temp_edges.push_back(R[5][0][2]);   //
    temp_edges.push_back(R[5][1][2]);   //
    temp_edges.push_back(R[5][2][2]);   //
    temp_edges.push_back(R[3][0][2]);   //
    temp_edges.push_back(R[3][1][2]);   //
    temp_edges.push_back(R[3][2][2]);   //
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[4][0][0] = Rtemp[2][0];
        R[4][0][1] = Rtemp[1][0];
        R[4][0][2] = Rtemp[0][0];
        R[4][1][0] = Rtemp[2][1];
        R[4][1][1] = Rtemp[1][1];
        R[4][1][2] = Rtemp[0][1];
        R[4][2][0] = Rtemp[2][2];
        R[4][2][1] = Rtemp[1][2];
        R[4][2][2] = Rtemp[0][2];
        R[2][2][0] = temp_edges[3];    //
        R[2][1][0] = temp_edges[4];    //
        R[2][0][0] = temp_edges[5];    //
        R[0][2][0] = temp_edges[6];    //
        R[0][1][0] = temp_edges[7];    //
        R[0][0][0] = temp_edges[8];    //
        R[5][0][2] = temp_edges[9];    //
        R[5][1][2] = temp_edges[10];   //
        R[5][2][2] = temp_edges[11];   //
        R[3][0][2] = temp_edges[12];   //
        R[3][1][2] = temp_edges[13];   //
        R[3][2][2] = temp_edges[14];   //
    } else {                           // counter
        R[4][0][0] = Rtemp[0][2];
        R[4][0][1] = Rtemp[1][2];
        R[4][0][2] = Rtemp[2][2];
        R[4][1][0] = Rtemp[0][1];
        R[4][1][1] = Rtemp[1][1];
        R[4][1][2] = Rtemp[2][1];
        R[4][2][0] = Rtemp[0][0];
        R[4][2][1] = Rtemp[1][0];
        R[4][2][2] = Rtemp[2][0];
        R[2][2][0] = temp_edges[9];    //
        R[2][1][0] = temp_edges[10];   //
        R[2][0][0] = temp_edges[11];   //
        R[0][2][0] = temp_edges[0];    //
        R[0][1][0] = temp_edges[1];    //
        R[0][0][0] = temp_edges[2];    //
        R[5][0][2] = temp_edges[3];    //
        R[5][1][2] = temp_edges[4];    //
        R[5][2][2] = temp_edges[5];    //
        R[3][0][2] = temp_edges[6];    //
        R[3][1][2] = temp_edges[7];    //
        R[3][2][2] = temp_edges[8];    //
    }
}
void turnB(char R[6][3][3], int c) {
    char Rtemp[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) { Rtemp[i][j] = R[5][i][j]; }
    }
    std::string temp_edges;
    temp_edges.push_back(R[4][2][0]);   //*
    temp_edges.push_back(R[4][1][0]);   //*
    temp_edges.push_back(R[4][0][0]);   //*
    temp_edges.push_back(R[0][0][0]);   //*
    temp_edges.push_back(R[0][0][1]);   //*
    temp_edges.push_back(R[0][0][2]);   //*
    temp_edges.push_back(R[1][0][2]);   //*
    temp_edges.push_back(R[1][1][2]);   //*
    temp_edges.push_back(R[1][2][2]);   //*
    temp_edges.push_back(R[3][0][0]);   //*
    temp_edges.push_back(R[3][0][1]);   //*
    temp_edges.push_back(R[3][0][2]);   //*
    temp_edges = temp_edges + temp_edges;
    if (c) {   // clockwise
        R[5][0][0] = Rtemp[2][0];
        R[5][0][1] = Rtemp[1][0];
        R[5][0][2] = Rtemp[0][0];
        R[5][1][0] = Rtemp[2][1];
        R[5][1][1] = Rtemp[1][1];
        R[5][1][2] = Rtemp[0][1];
        R[5][2][0] = Rtemp[2][2];
        R[5][2][1] = Rtemp[1][2];
        R[5][2][2] = Rtemp[0][2];
        R[4][2][0] = temp_edges[3];    //*
        R[4][1][0] = temp_edges[4];    //*
        R[4][0][0] = temp_edges[5];    //*
        R[0][0][0] = temp_edges[6];    //*
        R[0][0][1] = temp_edges[7];    //*
        R[0][0][2] = temp_edges[8];    //*
        R[1][0][2] = temp_edges[9];    //*
        R[1][1][2] = temp_edges[10];   //*
        R[1][2][2] = temp_edges[11];   //*
        R[3][0][0] = temp_edges[12];   //*
        R[3][0][1] = temp_edges[13];   //*
        R[3][0][2] = temp_edges[14];   //*
    } else {                           // counter
        R[5][0][0] = Rtemp[0][2];
        R[5][0][1] = Rtemp[1][2];
        R[5][0][2] = Rtemp[2][2];
        R[5][1][0] = Rtemp[0][1];
        R[5][1][1] = Rtemp[1][1];
        R[5][1][2] = Rtemp[2][1];
        R[5][2][0] = Rtemp[0][0];
        R[5][2][1] = Rtemp[1][0];
        R[5][2][2] = Rtemp[2][0];
        R[4][2][0] = temp_edges[9];    //*
        R[4][1][0] = temp_edges[10];   //*
        R[4][0][0] = temp_edges[11];   //*
        R[0][0][0] = temp_edges[0];    //*
        R[0][0][1] = temp_edges[1];    //*
        R[0][0][2] = temp_edges[2];    //*
        R[1][0][2] = temp_edges[3];    //*
        R[1][1][2] = temp_edges[4];    //*
        R[1][2][2] = temp_edges[5];    //*
        R[3][0][0] = temp_edges[6];    //*
        R[3][0][1] = temp_edges[7];    //*
        R[3][0][2] = temp_edges[8];    //*
    }
}
}   // namespace

void moving(char R[6][3][3], const std::vector<std::string>& moves) {
    // Strict parser: U R F D L B optionally followed by ' (counterclockwise) or 2 (double). Anything else is ignored.
    for (const auto& m : moves) {
        if (m.empty() || m.size() > 2) continue;
        if (m.size() == 2 && m[1] != '\'' && m[1] != '2') continue;
        int times = 1;
        int direction = 1;   // 1 = clockwise, 0 = counterclockwise (turnX convention)
        if (m.size() == 2 && m[1] == '\'') direction = 0;
        if (m.size() == 2 && m[1] == '2') {
            times = 2;
            direction = 0;
        }
        for (int k = 0; k < times; ++k) {
            switch (m[0]) {
            case 'U':
                turnU(R, direction);
                break;
            case 'R':
                turnR(R, direction);
                break;
            case 'F':
                turnF(R, direction);
                break;
            case 'D':
                turnD(R, direction);
                break;
            case 'L':
                turnL(R, direction);
                break;
            case 'B':
                turnB(R, direction);
                break;
            default:
                break;
            }
        }
    }
}

std::string encode(const char R[6][3][3]) {
    // Read-only: the D face is traversed reversed without modifying the received array.
    std::string out;
    out.reserve(54);
    for (int f = 0; f < 6; ++f)
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) out.push_back(f == 3 ? R[f][2 - i][2 - j] : R[f][i][j]);
    return out;
}

}   // namespace cube::detail

namespace cube {

std::string to_cube_not(const std::vector<std::string>& moves) {
    char R[6][3][3];
    detail::solved_facelets(R);
    detail::moving(R, moves);
    return detail::encode(R);
}

}   // namespace cube
