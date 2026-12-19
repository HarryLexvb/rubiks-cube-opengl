#include "camera.h"

#include <algorithm>
#include <cmath>

Camera::Camera(glm::vec3 position, glm::vec3 up, float yaw, float pitch)
    : Front(glm::vec3(0.0f, 0.0f, -1.0f)), MovementSpeed(SPEED), MouseSensitivity(SENSITIVITY), Zoom(ZOOM) {
    Position = position;
    WorldUp = up;
    Yaw = yaw;
    Pitch = pitch;
    updateCameraVectors();
}

Camera::Camera(float posX, float posY, float posZ, float upX, float upY, float upZ, float yaw, float pitch)
    : Front(glm::vec3(0.0f, 0.0f, -1.0f)), MovementSpeed(SPEED), MouseSensitivity(SENSITIVITY), Zoom(ZOOM) {
    Position = glm::vec3(posX, posY, posZ);
    WorldUp = glm::vec3(upX, upY, upZ);
    Yaw = yaw;
    Pitch = pitch;
    updateCameraVectors();
}

void Camera::ProcessKeyboard(Camera_Movement direction, float deltaTime) {
    const float velocity = MovementSpeed * deltaTime;
    if (direction == FORWARD) Position += Front * velocity;
    if (direction == BACKWARD) Position -= Front * velocity;
    if (direction == LEFT) Position -= Right * velocity;
    if (direction == RIGHT) Position += Right * velocity;
}

void Camera::ProcessMouseMovement(float xoffset, float yoffset, bool constrainPitch) {
    xoffset *= MouseSensitivity;
    yoffset *= MouseSensitivity;
    Yaw += xoffset;
    Pitch += yoffset;
    // make sure that when pitch is out of bounds, screen doesn't get flipped
    if (constrainPitch) {
        if (Pitch > 89.0f) Pitch = 89.0f;
        if (Pitch < -89.0f) Pitch = -89.0f;
    }
    updateCameraVectors();
}

void Camera::ProcessMouseScroll(float yoffset) {
    Zoom -= yoffset;
    if (Zoom < 1.0f) Zoom = 1.0f;
    if (Zoom > 45.0f) Zoom = 45.0f;
}

void Camera::Orbit(const glm::vec3& target, float dYaw, float dPitch) {
    // The target keeps its place on the screen: its offset is kept in the camera's own axes (right, up, forward) and
    // the camera is rebuilt from it. For a camera looking straight at the target this is the classic orbit; for one
    // that looks past it (the framing shifts the cube clear of the HUD) the cube does not jump to the screen centre.
    glm::vec3 rel = target - Position;
    if (glm::length(rel) < 0.5f) rel = Front * 0.5f;
    const glm::vec3 local(glm::dot(rel, Right), glm::dot(rel, Up), glm::dot(rel, Front));
    Yaw += dYaw;
    Pitch = std::min(89.0f, std::max(-89.0f, Pitch + dPitch));
    updateCameraVectors();
    Position = target - (Right * local.x + Up * local.y + Front * local.z);
}

void Camera::LookAt(const glm::vec3& target, const glm::vec3& pos) {
    glm::vec3 dir = target - pos;
    if (glm::length(dir) < 1e-6f) return;
    dir = glm::normalize(dir);
    Position = pos;
    Yaw = glm::degrees(std::atan2(dir.z, dir.x));
    Pitch = glm::degrees(std::asin(std::min(1.0f, std::max(-1.0f, dir.y))));
    updateCameraVectors();
}

void Camera::updateCameraVectors() {
    glm::vec3 front;
    front.x = std::cos(glm::radians(Yaw)) * std::cos(glm::radians(Pitch));
    front.y = std::sin(glm::radians(Pitch));
    front.z = std::sin(glm::radians(Yaw)) * std::cos(glm::radians(Pitch));
    Front = glm::normalize(front);
    // normalized: their length gets closer to 0 the more you look up or down, which would slow the movement
    Right = glm::normalize(glm::cross(Front, WorldUp));
    Up = glm::normalize(glm::cross(Right, Front));
}

void CameraTransition::start(const Camera& c, const glm::vec3& obj, const glm::vec3& destination) {
    Camera d = c;
    d.LookAt(obj, destination);
    target = obj;
    yaw0 = c.Yaw;
    pitch0 = c.Pitch;
    dist0 = glm::length(c.Position - obj);
    yaw1 = d.Yaw;
    pitch1 = d.Pitch;
    dist1 = glm::length(destination - obj);
    // take the shortest way around for yaw
    while (yaw1 - yaw0 > 180.0f) yaw1 -= 360.0f;
    while (yaw1 - yaw0 < -180.0f) yaw1 += 360.0f;
    t = 0.0f;
    active = true;
}

bool CameraTransition::advance(Camera& c, float dt) {
    if (!active) return false;
    t = std::min(1.0f, t + dt / duration);
    const float k = t * t * (3.0f - 2.0f * t);
    c.Yaw = yaw0 + (yaw1 - yaw0) * k;
    c.Pitch = pitch0 + (pitch1 - pitch0) * k;
    const float d = dist0 + (dist1 - dist0) * k;
    c.Orbit(target, 0.0f, 0.0f);   // recompute the vectors from Yaw/Pitch
    c.Position = target - c.Front * d;
    if (t >= 1.0f) active = false;
    return active;
}
