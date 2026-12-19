#pragma once
// Cubie: one piece of the cube (owns a VAO + 5 VBOs + an EBO, not copyable). Needs a current OpenGL context.
#include <array>
#include <vector>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "cube_math.h"

// Sticker colors (RGB values subtly different: the shader/UV also uses them as identity)
inline constexpr glm::vec3 RED{0.81f, 0.8f, 0.8f};   // a 3-component vector: x,y,z (r,g,b)
inline constexpr glm::vec3 GREEN{0.79f, 0.8f, 0.8f};
inline constexpr glm::vec3 BLUE{0.8f, 0.81f, 0.8f};
inline constexpr glm::vec3 WHITE{0.8f, 0.79f, 0.8f};
inline constexpr glm::vec3 YELLOW{0.8f, 0.8f, 0.81f};
inline constexpr glm::vec3 ORANGE{0.8f, 0.8f, 0.79f};
inline constexpr glm::vec3 BLACK{0.0f, 0.0f, 0.0f};

class Cubie {
public:
    ///------------------------Constructors------------------------///
    // Ownership: the object is the sole owner of a VAO, 5 VBOs and an EBO. That is why it is NOT copied; when moved,
    // the source is left empty (all handles 0) and only the destination releases. All CPU data is local
    // (std::array) and the size checks happen BEFORE any OpenGL resource is created: if something fails (exception),
    // there is nothing to release. The handles are created last, when nothing can throw anymore.
    Cubie(glm::vec3 center, glm::vec3 sideLength, const std::vector<glm::vec3>& colors,
          const std::vector<glm::vec2>& textCoords, GLuint program, unsigned int textureNum);

    Cubie(const Cubie&) = delete;
    Cubie& operator=(const Cubie&) = delete;

    Cubie(Cubie&& other) noexcept { take(other); }
    Cubie& operator=(Cubie&& other) noexcept {
        if (this != &other) {
            release();   // first release what was already owned
            take(other);
        }
        return *this;
    }

    ///------------------------Destructor------------------------///
    ~Cubie() { release(); }

    // Requires a current OpenGL context. Releases each resource only once; with handles at 0 it does nothing.
    void release() noexcept;

    static constexpr unsigned int VERTICES = 48;   // 24 border vertices + 24 sticker vertices (6 faces x 4 x 2)
    static constexpr unsigned int INDICES = 72;    // 24 triangles

    // Uploads the data to the GPU. The arrays have a fixed size: the type enforces the size the geometry requires.
    void start(const std::array<GLfloat, 144>& vertices, const std::array<GLfloat, 144>& colorCoords,
               const std::array<GLfloat, 96>& textureCoords, const std::array<GLuint, 72>& indices,
               const std::array<GLfloat, 144>& normals, const std::array<GLfloat, 96>& localUV);

    void draw();

    // The math lives in cube_math.h (no OpenGL) so it can be tested automatically.
    // Rotates the piece around the axis (0=X, 1=Y, 2=Z) through 'pivot', which must be the
    // cube center and not the global origin (so it stays correct if the cube was moved).
    void rotate(GLfloat angle, int axis, glm::vec3 pivot = glm::vec3(0.0f)) {
        cube_math::rotate(model, center_cube, angle, axis, pivot);
    }

    // Applies an already computed turn transformation (the same for all pieces of the layer)
    void applyTurn(const glm::mat4& turn) { cube_math::apply_turn(model, center_cube, turn); }
    // Normalizes the orientation after a turn ends (exact multiple of 90 degrees)
    void normalizeOrientation() { cube_math::snap_rotation(model); }

    void translate(glm::vec3 translation) { cube_math::translate(model, center_cube, translation); }

    // Moves the piece away from the cube's current center ('center')
    void ZoomOut(glm::vec3 center, float distance) { cube_math::zoomOut(model, center_cube, center, distance); }

    ///------------------------Variables------------------------///
    GLuint modelPos = 0;
    glm::mat4 model{1.0f};
    glm::vec3 center_cube{0.0f};
    unsigned int shaderProgram = 0, texture = 0;
    unsigned int vertexNum = 0, indexNum = 0;
    int orientation = 0;

private:
    void take(Cubie& o) noexcept {
        modelPos = o.modelPos;
        model = o.model;
        center_cube = o.center_cube;
        shaderProgram = o.shaderProgram;
        texture = o.texture;
        vertexNum = o.vertexNum;
        indexNum = o.indexNum;
        orientation = o.orientation;
        VAO = o.VAO;
        EBO = o.EBO;
        for (int i = 0; i < 5; ++i) {
            VBOs[i] = o.VBOs[i];
            o.VBOs[i] = 0;
        }
        o.VAO = 0;
        o.EBO = 0;
    }
    unsigned int VAO = 0, VBOs[5] = {0, 0, 0, 0, 0}, EBO = 0;   // VBOs: positions, colors, textures, normals, local UVs
};
