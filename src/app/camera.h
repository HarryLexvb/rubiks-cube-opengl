#pragma once
// Camera: computes the view matrices from the position and Euler angles. No OpenGL (GLM only).
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

inline constexpr unsigned int SCR_WIDTH = 1100;
inline constexpr unsigned int SCR_HEIGHT = 720;

// Defines several possible options for camera movement. Used as abstraction to stay away from window-system specific
// input methods
enum Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT };
// Default camera values
inline constexpr float YAW = -90.0f;
inline constexpr float PITCH = 0.0f;
inline constexpr float SPEED = 2.5f;
inline constexpr float SENSITIVITY = 0.1f;
inline constexpr float ZOOM = 45.0f;
// Planes of the projection (the renderer, the picking and the camera framing must agree on them)
inline constexpr float NEAR_PLANE = 0.1f;
inline constexpr float FAR_PLANE = 100.0f;

// An abstract camera class that processes input and calculates the corresponding Euler Angles, Vectors and Matrices for
// use in OpenGL
class Camera {
public:
    // camera Attributes
    glm::vec3 Position;
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;
    // euler Angles
    float Yaw;
    float Pitch;
    // camera options
    float MovementSpeed;
    float MouseSensitivity;
    float Zoom;
    // Projection planes. The far plane stays at FAR_PLANE; the near plane is pushed away from the camera when the scene
    // is far (see framing::near_plane), otherwise the 24-bit depth buffer cannot separate a sticker from the plastic
    // behind it and stickers turn black.
    float Near = NEAR_PLANE, Far = FAR_PLANE;

    // constructor with vectors
    Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
           float yaw = YAW, float pitch = PITCH);
    // constructor with scalar values
    Camera(float posX, float posY, float posZ, float upX, float upY, float upZ, float yaw, float pitch);

    // returns the view matrix calculated using Euler Angles and the LookAt Matrix
    glm::mat4 GetViewMatrix() const { return glm::lookAt(Position, Position + Front, Up); }

    // processes input received from any keyboard-like input system (abstracted from windowing systems)
    void ProcessKeyboard(Camera_Movement direction, float deltaTime);
    // processes input received from a mouse input system. Expects the offset value in both the x and y direction.
    void ProcessMouseMovement(float xoffset, float yoffset, bool constrainPitch = true);
    // processes input received from a mouse scroll-wheel event. Only requires input on the vertical wheel-axis
    void ProcessMouseScroll(float yoffset);
    // Orbits around 'target' keeping the distance: the cube turns "in the user's hand".
    void Orbit(const glm::vec3& target, float dYaw, float dPitch);
    // Places the camera at 'pos' looking at 'target'
    void LookAt(const glm::vec3& target, const glm::vec3& pos);
    // Sets the viewing direction (degrees) keeping the position
    void SetAngles(float yaw, float pitch) {
        Yaw = yaw;
        Pitch = pitch;
        updateCameraVectors();
    }

private:
    // calculates the front vector from the Camera's (updated) Euler Angles
    void updateCameraVectors();
};

// Smooth camera transition to a preset view: interpolates angles and distance around the target.
struct CameraTransition {
    bool active = false;
    float t = 0.0f, duration = 0.6f;
    float yaw0 = 0, pitch0 = 0, dist0 = 1, yaw1 = 0, pitch1 = 0, dist1 = 1;
    glm::vec3 target{0.0f};

    void start(const Camera& c, const glm::vec3& obj, const glm::vec3& destination);
    // true while it is still moving
    bool advance(Camera& c, float dt);
};
