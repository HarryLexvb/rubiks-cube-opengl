#include "application.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>

#include "move.h"
#include "options.h"
#include "random.h"

bool Application::demoHoldsKey(int key) const {
    for (const DemoActive& d : demos)
        if (d.action.type == guide::Action::Type::Keep && d.action.key == key) return true;
    return false;
}

Application& application_of(GLFWwindow* window) { return *static_cast<Application*>(glfwGetWindowUserPointer(window)); }

void configure_application(Application& application, GLFWwindow* window, const Options& options) {
    guide::Guide& gs = application.guideState;
    // Start in the menu, except for tests and benchmarks (which go straight to the game) or when another screen is
    // requested
    if (options.startInGame || options.bench || options.verify || (options.capture && options.screenInitial.empty())) {
        gs.screen = guide::Screen::Game;
        gs.gameInProgress = true;
    }
    if (options.screenInitial == "chapters") gs.choosingChapter = true;
    if (options.screenInitial == "keys")
        gs.screen = guide::Screen::Keys;
    else if (options.screenInitial == "tutorial") {
        gs.tutorial.start(-1);
        for (int i = 0; i < options.stepInitial; ++i) gs.tutorial.next();
        gs.screen = guide::Screen::Tutorial;
        gs.gameInProgress = true;
    }
    application.camera.MovementSpeed = 5.0f;
    // REAL framebuffer size from the start (with display scaling it differs from the window size)
    int fw = 0, fh = 0;
    glfwGetFramebufferSize(window, &fw, &fh);
    if (fw > 0 && fh > 0) {
        application.width = fw;
        application.height = fh;
    }
}

glm::vec3 destinationView(int i) {
    switch (i) {
    case 1:
        return glm::vec3(5.2f, 4.6f, 5.2f);   // isometric
    case 2:
        return glm::vec3(0.0f, 7.9f, 1.0f);   // top
    case 3:
        return glm::vec3(0.0f, 0.0f, -8.0f);   // back
    default:
        return glm::vec3(0.0f, 0.0f, 8.0f);   // front
    }
}

void scrambleRandom(CubeController& c, cube::ScrambleGenerator& generator) {
    if (!c.idle()) return;
    auto parsed = cube::parse_sequence(generator.scramble(15));
    if (!parsed || !c.scramble(*parsed)) {
        std::cout << "Scramble rejected; the state is preserved" << std::endl;
        return;
    }
    for (const cube::Move& m : *parsed) std::cout << m.notation() << ' ';
    std::cout << std::endl;
}

std::vector<glm::vec3> pieceCenters(const Rubik& r) {
    std::vector<glm::vec3> v;
    for (std::size_t i = 0; i < 27; ++i)
        if (const Cubie* p = r.piece(i)) v.push_back(p->center_cube);
    return v;
}

bool cubeTouchable(const CubeController& c) { return c.idle() && !c.choreographies().anyActive(); }
