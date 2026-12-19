#include "cubie.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

using Vertices = std::array<GLfloat, 144>;
using Indices = std::array<GLuint, 72>;

// Corner positions of the 12 faces (6 border + 6 sticker, 4 vertices each)
Vertices makeVertices(const glm::vec3& center, const glm::vec3& side) {
    const Vertices vertices = {{center.x - side.x,           center.y - side.y,           center.z - side.z,
                                center.x + side.x,           center.y - side.y,           center.z - side.z,
                                center.x + side.x,           center.y + side.y,           center.z - side.z,
                                center.x - side.x,           center.y + side.y,           center.z - side.z,
                                center.x + side.x,           center.y - side.y,           center.z + side.z,
                                center.x - side.x,           center.y - side.y,           center.z + side.z,
                                center.x - side.x,           center.y + side.y,           center.z + side.z,
                                center.x + side.x,           center.y + side.y,           center.z + side.z,
                                center.x - side.x,           center.y - side.y,           center.z - side.z,
                                center.x - side.x,           center.y - side.y,           center.z + side.z,
                                center.x + side.x,           center.y - side.y,           center.z + side.z,
                                center.x + side.x,           center.y - side.y,           center.z - side.z,
                                center.x + side.x,           center.y + side.y,           center.z - side.z,
                                center.x + side.x,           center.y + side.y,           center.z + side.z,
                                center.x - side.x,           center.y + side.y,           center.z + side.z,
                                center.x - side.x,           center.y + side.y,           center.z - side.z,
                                center.x - side.x,           center.y + side.y,           center.z - side.z,
                                center.x - side.x,           center.y + side.y,           center.z + side.z,
                                center.x - side.x,           center.y - side.y,           center.z + side.z,
                                center.x - side.x,           center.y - side.y,           center.z - side.z,
                                center.x + side.x,           center.y - side.y,           center.z - side.z,
                                center.x + side.x,           center.y - side.y,           center.z + side.z,
                                center.x + side.x,           center.y + side.y,           center.z + side.z,
                                center.x + side.x,           center.y + side.y,           center.z - side.z,
                                center.x - (side.x - 0.05f), center.y - (side.y - 0.05f), center.z - side.z - 0.001f,
                                center.x + (side.x - 0.05f), center.y - (side.y - 0.05f), center.z - side.z - 0.001f,
                                center.x + (side.x - 0.05f), center.y + (side.y - 0.05f), center.z - side.z - 0.001f,
                                center.x - (side.x - 0.05f), center.y + (side.y - 0.05f), center.z - side.z - 0.001f,
                                center.x + (side.x - 0.05f), center.y - (side.y - 0.05f), center.z + side.z + 0.001f,
                                center.x - (side.x - 0.05f), center.y - (side.y - 0.05f), center.z + side.z + 0.001f,
                                center.x - (side.x - 0.05f), center.y + (side.y - 0.05f), center.z + side.z + 0.001f,
                                center.x + (side.x - 0.05f), center.y + (side.y - 0.05f), center.z + side.z + 0.001f,
                                center.x - (side.x - 0.05f), center.y - side.y - 0.001f,  center.z - (side.z - 0.05f),
                                center.x - (side.x - 0.05f), center.y - side.y - 0.001f,  center.z + (side.z - 0.05f),
                                center.x + (side.x - 0.05f), center.y - side.y - 0.001f,  center.z + (side.z - 0.05f),
                                center.x + (side.x - 0.05f), center.y - side.y - 0.001f,  center.z - (side.z - 0.05f),
                                center.x + (side.x - 0.05f), center.y + side.y + 0.001f,  center.z - (side.z - 0.05f),
                                center.x + (side.x - 0.05f), center.y + side.y + 0.001f,  center.z + (side.z - 0.05f),
                                center.x - (side.x - 0.05f), center.y + side.y + 0.001f,  center.z + (side.z - 0.05f),
                                center.x - (side.x - 0.05f), center.y + side.y + 0.001f,  center.z - (side.z - 0.05f),
                                center.x - side.x - 0.001f,  center.y + (side.y - 0.05f), center.z - (side.z - 0.05f),
                                center.x - side.x - 0.001f,  center.y + (side.y - 0.05f), center.z + (side.z - 0.05f),
                                center.x - side.x - 0.001f,  center.y - (side.y - 0.05f), center.z + (side.z - 0.05f),
                                center.x - side.x - 0.001f,  center.y - (side.y - 0.05f), center.z - (side.z - 0.05f),
                                center.x + side.x + 0.001f,  center.y - (side.y - 0.05f), center.z - (side.z - 0.05f),
                                center.x + side.x + 0.001f,  center.y - (side.y - 0.05f), center.z + (side.z - 0.05f),
                                center.x + side.x + 0.001f,  center.y + (side.y - 0.05f), center.z + (side.z - 0.05f),
                                center.x + side.x + 0.001f,  center.y + (side.y - 0.05f), center.z - (side.z - 0.05f)}};
    return vertices;
}

Indices makeIndices() {
    const Indices indices = {{// 36 faces, 72 vertices
                              0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
                              12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23,
                              24, 25, 26, 24, 26, 27, 28, 29, 30, 28, 30, 31, 32, 33, 34, 32, 34, 35,
                              36, 37, 38, 36, 38, 39, 40, 41, 42, 40, 42, 43, 44, 45, 46, 44, 46, 47}};
    return indices;
}

// Normal of each vertex: the 12 faces (6 border and 6 sticker) follow the order -Z, +Z, -Y, +Y, -X, +X
const GLfloat normalOfFace[6][3] = {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0}};

std::array<GLfloat, 144> makeNormals() {
    std::array<GLfloat, 144> normals;
    for (int v = 0; v < 48; ++v) {
        const GLfloat* n = normalOfFace[(v / 4) % 6];
        normals[v * 3] = n[0];
        normals[v * 3 + 1] = n[1];
        normals[v * 3 + 2] = n[2];
    }
    return normals;
}

// Local coordinates (0..1) on each face for the sticker relief. Same tangent rule as the vertex
// shader: T = normalize(cross(up, n)) with up = Z if the normal is vertical and Y otherwise; B = cross(n, T).
// The sticker faces (indices 6..11) sit 0.05 further inside than the border ones.
std::array<GLfloat, 96> makeLocalUV(const Vertices& vertices, const glm::vec3& center, const glm::vec3& side) {
    std::array<GLfloat, 96> localUV;
    for (int v = 0; v < 48; ++v) {
        const GLfloat* nn = normalOfFace[(v / 4) % 6];
        const glm::vec3 n(nn[0], nn[1], nn[2]);
        const glm::vec3 up = (std::fabs(n.y) > 0.9f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 T = glm::normalize(glm::cross(up, n));
        const glm::vec3 B = glm::cross(n, T);
        const float inset = (v / 4) >= 6 ? 0.05f : 0.0f;
        const float hT = std::fabs(glm::dot(T, side)) - inset;
        const float hB = std::fabs(glm::dot(B, side)) - inset;
        const glm::vec3 p(vertices[v * 3] - center.x, vertices[v * 3 + 1] - center.y, vertices[v * 3 + 2] - center.z);
        localUV[v * 2] = glm::dot(p, T) / (2.0f * hT) + 0.5f;
        localUV[v * 2 + 1] = glm::dot(p, B) / (2.0f * hB) + 0.5f;
    }
    return localUV;
}

std::array<GLfloat, 144> makeColorCoords(const std::vector<glm::vec3>& colors) {
    // The first 6 faces (borders) are black; the next 6 carry the color of each sticker
    std::array<glm::vec3, 12> newColors;
    newColors.fill(BLACK);
    std::copy(colors.begin(), colors.end(), newColors.begin() + 6);
    std::array<GLfloat, 144> colorCoords;
    for (int i = 0; i < 144; i += 3) {
        colorCoords[i] = newColors[i / 12].x;
        colorCoords[i + 1] = newColors[i / 12].y;
        colorCoords[i + 2] = newColors[i / 12].z;
    }
    return colorCoords;
}

std::array<GLfloat, 96> makeTextureCoords(const std::vector<glm::vec2>& textCoords) {
    std::array<glm::vec2, 48> newTextCoords;
    for (int i = 0; i < 6; ++i) {
        newTextCoords[i * 4 + 0] = glm::vec2(0.0, 0.0);
        newTextCoords[i * 4 + 1] = glm::vec2(0.0, 0.01);
        newTextCoords[i * 4 + 2] = glm::vec2(0.01, 0.01);
        newTextCoords[i * 4 + 3] = glm::vec2(0.01, 0.0);
    }
    std::copy(textCoords.begin(), textCoords.end(), newTextCoords.begin() + 24);
    std::array<GLfloat, 96> textureCoords;
    for (int i = 0; i < 48; ++i) {
        textureCoords[i * 2] = newTextCoords[i].x;
        textureCoords[i * 2 + 1] = newTextCoords[i].y;
    }
    return textureCoords;
}

}   // namespace

// Ownership: the object is the sole owner of a VAO, 5 VBOs and an EBO. That is why it is NOT copied; when moved,
// the source is left empty (all handles 0) and only the destination releases. All CPU data is local
// (std::array) and the size checks happen BEFORE any OpenGL resource is created: if something fails (exception),
// there is nothing to release. The handles are created last, when nothing can throw anymore.
Cubie::Cubie(glm::vec3 center, glm::vec3 sideLength, const std::vector<glm::vec3>& colors,
             const std::vector<glm::vec2>& textCoords, GLuint program, unsigned int textureNum) {
    if (colors.size() != 6) throw std::invalid_argument("Cubie: 6 colors expected (one per face)");
    if (textCoords.size() != 24) throw std::invalid_argument("Cubie: 24 texture coordinates expected (4 per face)");
    vertexNum = VERTICES;
    indexNum = INDICES;
    shaderProgram = program;
    center_cube = center;
    texture = textureNum;
    model = glm::mat4(1.0);
    modelPos = glGetUniformLocation(shaderProgram, "model");
    glm::vec3 side = sideLength;
    side.x /= 2;
    side.y /= 2;
    side.z /= 2;

    const std::array<GLfloat, 144> colorCoords = makeColorCoords(colors);
    const std::array<GLfloat, 96> textureCoords = makeTextureCoords(textCoords);
    const Vertices vertices = makeVertices(center, side);
    const Indices indices = makeIndices();
    const std::array<GLfloat, 144> normals = makeNormals();
    const std::array<GLfloat, 96> localUV = makeLocalUV(vertices, center, side);
    try {
        start(vertices, colorCoords, textureCoords, indices, normals, localUV);
    } catch (...) {
        release();   // if the constructor throws the destructor does not run: free what was already created
        throw;
    }
}

void Cubie::release() noexcept {
    if (VAO != 0) glDeleteVertexArrays(1, &VAO);
    if (VBOs[0] != 0 || VBOs[1] != 0 || VBOs[2] != 0 || VBOs[3] != 0 || VBOs[4] != 0) glDeleteBuffers(5, VBOs);
    if (EBO != 0) glDeleteBuffers(1, &EBO);
    VAO = 0;
    EBO = 0;
    VBOs[0] = VBOs[1] = VBOs[2] = VBOs[3] = VBOs[4] = 0;
}

void Cubie::start(const std::array<GLfloat, 144>& vertices, const std::array<GLfloat, 144>& colorCoords,
                  const std::array<GLfloat, 96>& textureCoords, const std::array<GLuint, 72>& indices,
                  const std::array<GLfloat, 144>& normals, const std::array<GLfloat, 96>& localUV) {
    glGenVertexArrays(1, &VAO);
    glGenBuffers(5, VBOs);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBOs[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(GLfloat), (void*)nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, VBOs[1]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(colorCoords), colorCoords.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(GLfloat), (void*)nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, VBOs[2]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(textureCoords), textureCoords.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), (void*)nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, VBOs[3]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(normals), normals.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(GLfloat), (void*)nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, VBOs[4]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(localUV), localUV.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), (void*)nullptr);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices.data(), GL_STATIC_DRAW);
}

void Cubie::draw() {
    // The program and the texture (common to all pieces) are set by the Renderer once per frame
    glBindVertexArray(VAO);
    glUniformMatrix4fv(modelPos, 1, GL_FALSE, &model[0][0]);
    glDrawElements(GL_TRIANGLES, (GLsizei)indexNum, GL_UNSIGNED_INT, nullptr);
}
