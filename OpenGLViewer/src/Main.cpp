#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Shader.h"
#include "Mesh.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

// -----------------------------------------------------------------------------
// Window & Camera State
// -----------------------------------------------------------------------------
int gWidth = 1280, gHeight = 720;

glm::vec3 gCamPos(12.5f, 3.2f, 13.5f);
glm::vec3 gCamFront(-0.62f, -0.10f, -0.78f);
const glm::vec3 gWorldUp(0.0f, 1.0f, 0.0f);
float gYaw = -128.0f, gPitch = -6.0f, gFov = 55.0f;

bool gMouseCaptured = true;
bool gFirstMouse = true;
float gLastX = 640.0f, gLastY = 360.0f;

// -----------------------------------------------------------------------------
// Scene Manipulation & Interactive Feature Toggles
// -----------------------------------------------------------------------------
glm::vec3 gScenePos(0.0f);
float gSceneYaw = 0.0f;
float gSceneScale = 1.0f;

enum RenderMode { MODE_SMOOTH = 0, MODE_WIREFRAME = 1, MODE_POINTS = 2, MODE_FLAT = 3 };
RenderMode gRenderMode = MODE_SMOOTH;

bool gMoonEnabled = true;
bool gPointLightsEnabled = true;
bool gSpotLightsEnabled = true;
bool gFlickerEnabled = true;

bool gUseShadows = true;
bool gUseFog = true;
bool gUseRain = true;
bool gUseWind = true;
bool gUseCollision = true;
bool gCameraTour = false;

// Animated Object Component States
bool gFrontDoorOpen = false;
float gFrontDoorAngle = 0.0f;

bool gGarageDoorOpen = false;
float gGarageDoorSlide = 0.0f;

bool gCarDoorsOpen = false;
float gCarDoorAngle = 0.0f;

bool gVentSpinning = true;
float gVentAngle = 0.0f;

bool gWheelsSpinning = true;
float gWheelAngle = 0.0f;

// -----------------------------------------------------------------------------
// Lighting Definitions (exact OpenGL coordinates from scene_data.json)
// -----------------------------------------------------------------------------
struct PointLightDef {
    glm::vec3 pos;
    glm::vec3 color;
    float intensity;
    glm::vec3 atten; // const, linear, quad
    bool flickers;
};

struct SpotLightDef {
    glm::vec3 pos;
    glm::vec3 dir;
    glm::vec3 color;
    float intensity;
    glm::vec3 atten;
    float innerDeg;
    float outerDeg;
    bool isHeadlight;
};

const glm::vec3 MOON_DIR = glm::normalize(glm::vec3(-0.35f, -0.82f, -0.45f));

std::vector<PointLightDef> gPointLights = {
    { { -5.0f, 2.9f, -2.6f },{ 1.0f, 0.75f, 0.4f },  1.7f,{ 1.0f, 0.22f, 0.20f }, true },  // Entrance Wall Lamp
    { { -8.5f, 3.3f, -5.0f },{ 0.75f, 0.90f, 1.0f }, 1.2f,{ 1.0f, 0.35f, 0.44f }, true },  // Interior 01
    { { -6.6f, 3.3f, -7.5f },{ 0.75f, 0.90f, 1.0f }, 1.2f,{ 1.0f, 0.35f, 0.44f }, false }, // Interior 02
    { { -5.0f, 3.3f, -5.4f },{ 0.75f, 0.90f, 1.0f }, 1.2f,{ 1.0f, 0.35f, 0.44f }, false }, // Interior 03
    { { -8.1f, 2.3f, -3.1f },{ 0.30f, 0.90f, 1.0f }, 1.2f,{ 1.0f, 0.50f, 0.50f }, true },  // Neon CLOSED
    { { 3.4f, 4.5f,  0.5f },{ 0.78f, 0.90f, 1.0f }, 2.4f,{ 1.0f, 0.14f, 0.07f }, false }, // Canopy 01
    { { 5.8f, 4.5f,  0.5f },{ 0.78f, 0.90f, 1.0f }, 2.4f,{ 1.0f, 0.14f, 0.07f }, false }, // Canopy 02
    { { 8.2f, 4.5f,  0.5f },{ 0.78f, 0.90f, 1.0f }, 2.4f,{ 1.0f, 0.14f, 0.07f }, true },  // Canopy 03 (flicker)
    { { 6.0f, 4.5f,  2.6f },{ 0.78f, 0.90f, 1.0f }, 2.4f,{ 1.0f, 0.14f, 0.07f }, false }, // Canopy 04
    { { 5.5f, 6.15f, 4.9f },{ 1.0f, 0.25f, 0.55f }, 2.6f,{ 1.0f, 0.07f, 0.017f }, true }, // Neon GAS (pink)
    { { 4.0f, 1.6f,  0.8f },{ 0.30f, 1.00f, 0.30f }, 0.5f,{ 1.0f, 1.20f, 2.00f }, false }, // Pump 01 LCD
    { { 8.0f, 1.6f,  0.8f },{ 0.30f, 1.00f, 0.30f }, 0.5f,{ 1.0f, 1.20f, 2.00f }, false }  // Pump 02 LCD
};

std::vector<SpotLightDef> gSpotLights = {
    { { -13.0f, 7.63f, 6.55f },{ 0.0f, -1.0f, -0.15f },{ 1.0f, 0.72f, 0.38f }, 3.6f,{ 1.0f, 0.045f, 0.0075f }, 30.0f, 55.0f, false },
    { { 0.0f, 7.63f, 6.55f },{ 0.0f, -1.0f, -0.15f },{ 1.0f, 0.72f, 0.38f }, 3.6f,{ 1.0f, 0.045f, 0.0075f }, 30.0f, 55.0f, false },
    { { 11.5f, 7.63f, 6.55f },{ 0.0f, -1.0f, -0.15f },{ 1.0f, 0.72f, 0.38f }, 3.6f,{ 1.0f, 0.045f, 0.0075f }, 30.0f, 55.0f, false },
    { { 9.8896f, 0.72f, 2.0347f },{ 0.9988f, -0.04f, -0.05f },{ 1.0f, 0.95f, 0.80f }, 4.5f,{ 1.0f, 0.09f, 0.032f }, 14.0f, 24.0f, true },
    { { 9.9446f, 0.72f, 3.1334f },{ 0.9988f, -0.04f, -0.05f },{ 1.0f, 0.95f, 0.80f }, 4.5f,{ 1.0f, 0.09f, 0.032f }, 14.0f, 24.0f, true }
};

// -----------------------------------------------------------------------------
// Helper Functions
// -----------------------------------------------------------------------------
float flickerFactor(float t, float seed) {
    if (!gFlickerEnabled) return 1.0f;
    float s = std::sin(t * 17.0f + seed) * std::sin(t * 7.3f + seed * 2.1f) * std::sin(t * 2.1f + seed);
    return (s > 0.58f) ? 0.18f : 1.0f;
}

glm::mat4 rotateAroundPivot(const glm::vec3& pivot, float angleRad, const glm::vec3& axis) {
    glm::mat4 m(1.0f);
    m = glm::translate(m, pivot);
    m = glm::rotate(m, angleRad, axis);
    m = glm::translate(m, -pivot);
    return m;
}

bool collidesWithScene(const glm::vec3& worldPos, const Model& staticModel, const glm::mat4& invSceneMat) {
    if (!gUseCollision) return false;
    glm::vec3 p = glm::vec3(invSceneMat * glm::vec4(worldPos, 1.0f));
    const float r = 0.38f;
    const float h = 0.55f;

    for (const auto& obj : staticModel.objects) {
        if (!obj.collidable) continue;
        // Allow walking into the garage when the garage door is raised
        if (obj.name == "Garage_Door" && gGarageDoorSlide > 1.8f) continue;

        if (p.x + r > obj.bounds.minB.x && p.x - r < obj.bounds.maxB.x &&
            p.y + h > obj.bounds.minB.y && p.y - h < obj.bounds.maxB.y &&
            p.z + r > obj.bounds.minB.z && p.z - r < obj.bounds.maxB.z) {
            return true;
        }
    }

    // Closed front door collision box (between x=-5.54..-4.46, y=0.15..2.43, z=-3.20..-3.05)
    if (gFrontDoorAngle < 35.0f) {
        if (p.x + r > -5.54f && p.x - r < -4.46f &&
            p.y + h > 0.15f && p.y - h < 2.43f &&
            p.z + r > -3.20f && p.z - r < -3.05f) {
            return true;
        }
    }
    return false;
}

// -----------------------------------------------------------------------------
// Rain + Wind Particle System
// -----------------------------------------------------------------------------
struct RainDrop {
    glm::vec3 pos;
    float speed;
};

class RainSystem {
public:
    static constexpr int COUNT = 3000;
    std::vector<RainDrop> drops;
    std::vector<glm::vec3> lineVerts;
    unsigned int vao = 0, vbo = 0;

    void init() {
        drops.resize(COUNT);
        lineVerts.resize(COUNT * 2);
        for (auto& d : drops) {
            d.pos = glm::vec3(randf(-20.0f, 20.0f), randf(0.0f, 16.0f), randf(-20.0f, 20.0f));
            d.speed = randf(12.0f, 19.0f);
        }
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, lineVerts.size() * sizeof(glm::vec3), nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glBindVertexArray(0);
    }

    void update(float dt, float time, const glm::vec3& center, bool windOn) {
        glm::vec3 wind = windOn
            ? glm::vec3(3.2f + 1.4f * std::sin(time * 0.7f), 0.0f, 1.6f + 0.8f * std::cos(time * 0.5f))
            : glm::vec3(0.0f);

        for (int i = 0; i < COUNT; ++i) {
            auto& d = drops[i];
            d.pos.y -= d.speed * dt;
            d.pos += wind * dt;

            if (d.pos.y < -0.5f) d.pos.y = center.y + randf(10.0f, 16.0f);
            if (d.pos.x < center.x - 20.0f) d.pos.x += 40.0f;
            if (d.pos.x > center.x + 20.0f) d.pos.x -= 40.0f;
            if (d.pos.z < center.z - 20.0f) d.pos.z += 40.0f;
            if (d.pos.z > center.z + 20.0f) d.pos.z -= 40.0f;

            glm::vec3 streak = glm::normalize(glm::vec3(wind.x, -d.speed, wind.z)) * 0.32f;
            lineVerts[2 * i + 0] = d.pos;
            lineVerts[2 * i + 1] = d.pos + streak;
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, lineVerts.size() * sizeof(glm::vec3), lineVerts.data());
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawArrays(GL_LINES, 0, COUNT * 2);
        glBindVertexArray(0);
    }

    void cleanup() {
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }

private:
    static float randf(float a, float b) {
        return a + (b - a) * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX));
    }
};

// -----------------------------------------------------------------------------
// GLFW Callbacks
// -----------------------------------------------------------------------------
void framebufferSizeCallback(GLFWwindow*, int w, int h) {
    gWidth = std::max(1, w);
    gHeight = std::max(1, h);
    glViewport(0, 0, gWidth, gHeight);
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (!gMouseCaptured || gCameraTour) return;
    if (gFirstMouse) {
        gLastX = (float)xpos;
        gLastY = (float)ypos;
        gFirstMouse = false;
    }
    float xoffset = ((float)xpos - gLastX) * 0.12f;
    float yoffset = (gLastY - (float)ypos) * 0.12f;
    gLastX = (float)xpos;
    gLastY = (float)ypos;

    gYaw += xoffset;
    gPitch = std::max(-89.0f, std::min(89.0f, gPitch + yoffset));

    glm::vec3 front;
    front.x = std::cos(glm::radians(gYaw)) * std::cos(glm::radians(gPitch));
    front.y = std::sin(glm::radians(gPitch));
    front.z = std::sin(glm::radians(gYaw)) * std::cos(glm::radians(gPitch));
    gCamFront = glm::normalize(front);
}

void scrollCallback(GLFWwindow*, double, double yoffset) {
    gFov = std::max(20.0f, std::min(85.0f, gFov - (float)yoffset * 2.5f));
}

void keyCallback(GLFWwindow* win, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(win, true); break;
    case GLFW_KEY_M:
        gMouseCaptured = !gMouseCaptured;
        glfwSetInputMode(win, GLFW_CURSOR, gMouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        gFirstMouse = true;
        break;
    case GLFW_KEY_F1: gRenderMode = MODE_SMOOTH; break;
    case GLFW_KEY_F2: gRenderMode = MODE_WIREFRAME; break;
    case GLFW_KEY_F3: gRenderMode = MODE_POINTS; break;
    case GLFW_KEY_F4: gRenderMode = MODE_FLAT; break;
    case GLFW_KEY_1: gMoonEnabled = !gMoonEnabled; break;
    case GLFW_KEY_2: gPointLightsEnabled = !gPointLightsEnabled; break;
    case GLFW_KEY_3: gSpotLightsEnabled = !gSpotLightsEnabled; break;
    case GLFW_KEY_4: gFlickerEnabled = !gFlickerEnabled; break;
    case GLFW_KEY_O: gFrontDoorOpen = !gFrontDoorOpen; break;
    case GLFW_KEY_G: gGarageDoorOpen = !gGarageDoorOpen; break;
    case GLFW_KEY_C: gCarDoorsOpen = !gCarDoorsOpen; break;
    case GLFW_KEY_V: gVentSpinning = !gVentSpinning; break;
    case GLFW_KEY_B: gWheelsSpinning = !gWheelsSpinning; break;
    case GLFW_KEY_T: gCameraTour = !gCameraTour; break;
    case GLFW_KEY_H: gUseShadows = !gUseShadows; break;
    case GLFW_KEY_F: gUseFog = !gUseFog; break;
    case GLFW_KEY_P: gUseRain = !gUseRain; break;
    case GLFW_KEY_N: gUseWind = !gUseWind; break;
    case GLFW_KEY_K: gUseCollision = !gUseCollision; break;
    case GLFW_KEY_R:
        gScenePos = glm::vec3(0.0f);
        gSceneYaw = 0.0f;
        gSceneScale = 1.0f;
        gCamPos = glm::vec3(12.5f, 3.2f, 13.5f);
        gYaw = -128.0f; gPitch = -6.0f; gFov = 55.0f;
        gCameraTour = false;
        break;
    default: break;
    }
}

void processContinuousInput(GLFWwindow* win, float dt, const Model& staticModel, const glm::mat4& invSceneMat) {
    // Camera free movement (with sliding AABB collision resolution)
    if (!gCameraTour) {
        float speed = (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 10.5f : 5.0f;
        glm::vec3 right = glm::normalize(glm::cross(gCamFront, gWorldUp));
        glm::vec3 move(0.0f);

        if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) move += gCamFront;
        if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) move -= gCamFront;
        if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) move += right;
        if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) move -= right;
        if (glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) move += gWorldUp;
        if (glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) move -= gWorldUp;

        if (glm::length(move) > 0.001f) {
            glm::vec3 delta = glm::normalize(move) * speed * dt;
            // Resolve per axis so the camera smoothly slides along walls
            glm::vec3 tryX = gCamPos + glm::vec3(delta.x, 0.0f, 0.0f);
            if (!collidesWithScene(tryX, staticModel, invSceneMat)) gCamPos.x = tryX.x;

            glm::vec3 tryZ = gCamPos + glm::vec3(0.0f, 0.0f, delta.z);
            if (!collidesWithScene(tryZ, staticModel, invSceneMat)) gCamPos.z = tryZ.z;

            glm::vec3 tryY = gCamPos + glm::vec3(0.0f, delta.y, 0.0f);
            if (tryY.y >= 0.65f && !collidesWithScene(tryY, staticModel, invSceneMat)) gCamPos.y = tryY.y;
        }
    }

    // Whole-scene transformations (Translation, Rotation, Scaling)
    float transSpeed = 4.5f * dt;
    if (glfwGetKey(win, GLFW_KEY_UP) == GLFW_PRESS)    gScenePos.z -= transSpeed;
    if (glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS)  gScenePos.z += transSpeed;
    if (glfwGetKey(win, GLFW_KEY_LEFT) == GLFW_PRESS)  gScenePos.x -= transSpeed;
    if (glfwGetKey(win, GLFW_KEY_RIGHT) == GLFW_PRESS) gScenePos.x += transSpeed;
    if (glfwGetKey(win, GLFW_KEY_Q) == GLFW_PRESS)     gSceneYaw -= 35.0f * dt;
    if (glfwGetKey(win, GLFW_KEY_E) == GLFW_PRESS)     gSceneYaw += 35.0f * dt;
    if (glfwGetKey(win, GLFW_KEY_Z) == GLFW_PRESS)     gSceneScale = std::max(0.25f, gSceneScale - 0.5f * dt);
    if (glfwGetKey(win, GLFW_KEY_X) == GLFW_PRESS)     gSceneScale = std::min(2.50f, gSceneScale + 0.5f * dt);
}

unsigned int createSkyboxCubeVAO() {
    float verts[] = {
        -1,-1,-1,  -1, 1,-1,   1, 1,-1,   1, 1,-1,   1,-1,-1,  -1,-1,-1,
        -1,-1, 1,  -1,-1,-1,  -1, 1,-1,  -1, 1,-1,  -1, 1, 1,  -1,-1, 1,
         1,-1,-1,   1,-1, 1,   1, 1, 1,   1, 1, 1,   1, 1,-1,   1,-1,-1,
        -1,-1, 1,  -1, 1, 1,   1, 1, 1,   1, 1, 1,   1,-1, 1,  -1,-1, 1,
        -1, 1,-1,   1, 1,-1,   1, 1, 1,   1, 1, 1,  -1, 1, 1,  -1, 1,-1,
        -1,-1,-1,  -1,-1, 1,   1,-1,-1,   1,-1,-1,  -1,-1, 1,   1,-1, 1
    };
    unsigned int vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);
    return vao;
}

void printControls() {
    std::cout << "\n================ ABANDONED GAS STATION - OPENGL CONTROLS ================\n"
        << "  Camera:   W/A/S/D + Space/LCtrl + Mouse Look + Scroll FOV | M: Cursor\n"
        << "  Scene:    Arrows: Translate | Q/E: Rotate | Z/X: Scale | R: Reset\n"
        << "  Shading:  F1: Smooth | F2: Wireframe | F3: Points | F4: Flat Polygonal\n"
        << "  Lights:   1: Moon | 2: Point Lights | 3: Spotlights | 4: Neon Flicker\n"
        << "  Animate:  O: Front Door | G: Garage Door | C: Car Doors\n"
        << "            V: Roof Vent Fan | B: Car Wheels | T: Auto Camera Tour\n"
        << "  Effects:  H: Shadows | F: Fog | P: Rain | N: Wind | K: Collision\n"
        << "  Exit:     ESC\n"
        << "=========================================================================\n\n";
}

// -----------------------------------------------------------------------------
// Main Entry Point
// -----------------------------------------------------------------------------
int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW.\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Abandoned Gas Station - OpenGL", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window.\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD.\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glPointSize(3.0f);

    // Load shaders
    Shader sceneShader("shaders/scene.vert", "shaders/scene.frag");
    Shader shadowShader("shaders/shadow.vert", "shaders/shadow.frag");
    Shader skyboxShader("shaders/skybox.vert", "shaders/skybox.frag");
    Shader rainShader("shaders/rain.vert", "shaders/rain.frag");

    // Load models (relative to OpenGLViewer/ working directory)
    Model staticModel;
    staticModel.loadOBJ("../Exports/gas_station_static.obj", "../Exports/", { "GasStation_Door_Front" });

    Model frontDoorModel;
    frontDoorModel.loadOBJ("../Exports/front_door.obj", "../Exports/");

    // Shadow Map FBO (2048x2048 depth texture)
    const unsigned int SHADOW_SIZE = 2048;
    unsigned int shadowFBO = 0, shadowMap = 0;
    glGenFramebuffers(1, &shadowFBO);
    glGenTextures(1, &shadowMap);
    glBindTexture(GL_TEXTURE_2D, shadowMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_SIZE, SHADOW_SIZE, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    unsigned int skyboxVAO = createSkyboxCubeVAO();
    RainSystem rain;
    rain.init();

    // Locate animated objects from gas_station_static.obj
    SceneObject* objGarageDoor = staticModel.findObject("Garage_Door");
    SceneObject* objVentFan = staticModel.findObject("GasStation_VentFan_Blades");
    SceneObject* objCarDoorL = staticModel.findObject("Car_Door_Left");
    SceneObject* objCarDoorR = staticModel.findObject("Car_Door_Right");
    SceneObject* objWheelFL = staticModel.findObject("Car_Wheel_FL");
    SceneObject* objWheelFR = staticModel.findObject("Car_Wheel_FR");
    SceneObject* objWheelRL = staticModel.findObject("Car_Wheel_RL");
    SceneObject* objWheelRR = staticModel.findObject("Car_Wheel_RR");
    SceneObject* objNeonGas = staticModel.findObject("Neon_Sign_Gas");
    SceneObject* objNeonGasFrm = staticModel.findObject("Neon_Sign_Gas_Frame");
    SceneObject* objNeonClosed = staticModel.findObject("Neon_Sign_Closed");

    printControls();

    float lastTime = (float)glfwGetTime();
    float titleTimer = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = std::min(now - lastTime, 0.05f);
        lastTime = now;

        // Build global scene matrix (Translation * Rotation * Scale)
        glm::mat4 sceneMat(1.0f);
        sceneMat = glm::translate(sceneMat, gScenePos);
        sceneMat = glm::rotate(sceneMat, glm::radians(gSceneYaw), glm::vec3(0.0f, 1.0f, 0.0f));
        sceneMat = glm::scale(sceneMat, glm::vec3(gSceneScale));
        glm::mat4 invSceneMat = glm::inverse(sceneMat);

        processContinuousInput(window, dt, staticModel, invSceneMat);

        // Optional cinematic camera tour animation
        glm::vec3 activeCamPos = gCamPos;
        glm::mat4 view;
        if (gCameraTour) {
            float angle = now * 0.28f;
            activeCamPos = glm::vec3(std::cos(angle) * 18.0f, 4.2f + std::sin(angle * 2.0f) * 1.4f,
                std::sin(angle) * 15.0f + 1.5f);
            view = glm::lookAt(activeCamPos, glm::vec3(0.0f, 2.2f, -1.5f), gWorldUp);
        }
        else {
            view = glm::lookAt(gCamPos, gCamPos + gCamFront, gWorldUp);
        }

        // Update object-component animations
        float targetFront = gFrontDoorOpen ? 95.0f : 0.0f;
        gFrontDoorAngle += (targetFront - gFrontDoorAngle) * std::min(1.0f, dt * 4.5f);

        float targetGarage = gGarageDoorOpen ? 2.55f : 0.0f;
        gGarageDoorSlide += (targetGarage - gGarageDoorSlide) * std::min(1.0f, dt * 3.0f);

        float targetCarDoor = gCarDoorsOpen ? 65.0f : 0.0f;
        gCarDoorAngle += (targetCarDoor - gCarDoorAngle) * std::min(1.0f, dt * 4.5f);

        if (gVentSpinning)   gVentAngle += glm::radians(360.0f) * dt; // 60 RPM
        if (gWheelsSpinning) gWheelAngle += glm::radians(180.0f) * dt;

        // Place front_door.obj into the front wall opening and swing around its +X hinge
        glm::mat4 frontDoorLocal(1.0f);
        frontDoorLocal = glm::translate(frontDoorLocal, glm::vec3(-5.54f, 0.15f, -3.105f));
        frontDoorLocal = frontDoorLocal * rotateAroundPivot(
            glm::vec3(1.08f, 0.0f, -0.02f), glm::radians(gFrontDoorAngle), glm::vec3(0.0f, 1.0f, 0.0f));
        for (auto& o : frontDoorModel.objects) o.animTransform = frontDoorLocal;

        if (objGarageDoor) {
            objGarageDoor->animTransform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, gGarageDoorSlide, 0.0f));
        }
        if (objVentFan) {
            objVentFan->animTransform = rotateAroundPivot(
                glm::vec3(-12.0f, 4.32f, -5.5f), gVentAngle, glm::vec3(0.0f, 1.0f, 0.0f));
        }
        if (objCarDoorL) {
            objCarDoorL->animTransform = rotateAroundPivot(
                glm::vec3(8.2941f, 0.82f, 1.7641f), glm::radians(gCarDoorAngle), glm::vec3(0.0f, -1.0f, 0.0f));
        }
        if (objCarDoorR) {
            objCarDoorR->animTransform = rotateAroundPivot(
                glm::vec3(8.3841f, 0.82f, 3.5619f), glm::radians(-gCarDoorAngle), glm::vec3(0.0f, -1.0f, 0.0f));
        }
        if (objWheelFL) objWheelFL->animTransform = rotateAroundPivot(glm::vec3(8.9782f, 0.46f, 1.83f), gWheelAngle, glm::vec3(0.0f, 0.0f, -1.0f));
        if (objWheelFR) objWheelFR->animTransform = rotateAroundPivot(glm::vec3(9.0582f, 0.46f, 3.428f), gWheelAngle, glm::vec3(0.0f, 0.0f, -1.0f));
        if (objWheelRL) objWheelRL->animTransform = rotateAroundPivot(glm::vec3(6.1817f, 0.46f, 1.97f), gWheelAngle, glm::vec3(0.0f, 0.0f, -1.0f));
        if (objWheelRR) objWheelRR->animTransform = rotateAroundPivot(glm::vec3(6.2617f, 0.46f, 3.568f), gWheelAngle, glm::vec3(0.0f, 0.0f, -1.0f));

        // Neon sign emissive flicker
        float neonGasFlicker = flickerFactor(now, 1.7f);
        float neonClosedFlicker = flickerFactor(now, 4.3f);
        if (objNeonGas)    objNeonGas->emissionBoost = gPointLightsEnabled ? 2.8f * neonGasFlicker : 0.1f;
        if (objNeonGasFrm) objNeonGasFrm->emissionBoost = gPointLightsEnabled ? 2.2f * neonGasFlicker : 0.1f;
        if (objNeonClosed) objNeonClosed->emissionBoost = gPointLightsEnabled ? 2.5f * neonClosedFlicker : 0.1f;

        if (gUseRain) rain.update(dt, now, activeCamPos, gUseWind);

        // ---------------------------------------------------------------------
        // PASS 1: Directional Moonlight Shadow Map
        // ---------------------------------------------------------------------
        glm::vec3 moonWorldDir = glm::normalize(glm::mat3(sceneMat) * MOON_DIR);
        glm::vec3 lightPos = gScenePos - moonWorldDir * 28.0f;
        glm::mat4 lightProj = glm::ortho(-24.0f, 24.0f, -20.0f, 20.0f, 1.0f, 65.0f);
        glm::mat4 lightView = glm::lookAt(lightPos, gScenePos, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 lightSpaceMatrix = lightProj * lightView;

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glClear(GL_DEPTH_BUFFER_BIT);
        if (gUseShadows) {
            shadowShader.use();
            shadowShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
            staticModel.drawDepthOnly(shadowShader, sceneMat);
            frontDoorModel.drawDepthOnly(shadowShader, sceneMat);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // ---------------------------------------------------------------------
        // PASS 2: Main Lit Scene
        // ---------------------------------------------------------------------
        glViewport(0, 0, gWidth, gHeight);
        glClearColor(0.012f, 0.020f, 0.038f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 proj = glm::perspective(glm::radians(gFov), (float)gWidth / (float)gHeight, 0.1f, 160.0f);

        if (gRenderMode == MODE_WIREFRAME)   glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else if (gRenderMode == MODE_POINTS) glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
        else                                 glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        sceneShader.use();
        sceneShader.setMat4("uView", view);
        sceneShader.setMat4("uProjection", proj);
        sceneShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
        sceneShader.setVec3("uCamPos", activeCamPos);
        sceneShader.setInt("uFlatShading", gRenderMode == MODE_FLAT ? 1 : 0);
        sceneShader.setInt("uUseShadows", gUseShadows ? 1 : 0);
        sceneShader.setInt("uUseFog", gUseFog ? 1 : 0);
        sceneShader.setFloat("uFogDensity", 0.026f);
        sceneShader.setVec3("uFogColor", glm::vec3(0.018f, 0.032f, 0.060f));

        // Bind shadow map to texture unit 5
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, shadowMap);
        sceneShader.setInt("uShadowMap", 5);

        // Upload Directional Light (Moon)
        sceneShader.setVec3("uDirLight.direction", moonWorldDir);
        sceneShader.setVec3("uDirLight.color", glm::vec3(0.55f, 0.65f, 0.85f));
        sceneShader.setFloat("uDirLight.intensity", gMoonEnabled ? 0.55f : 0.0f);

        // Upload Point Lights (transformed with sceneMat so lighting stays attached when moving scene)
        sceneShader.setInt("uNumPointLights", (int)gPointLights.size());
        for (size_t i = 0; i < gPointLights.size(); ++i) {
            std::string p = "uPointLights[" + std::to_string(i) + "].";
            glm::vec3 worldPos = glm::vec3(sceneMat * glm::vec4(gPointLights[i].pos, 1.0f));
            float fl = gPointLights[i].flickers ? flickerFactor(now, (float)i * 1.9f + 0.5f) : 1.0f;
            sceneShader.setVec3(p + "position", worldPos);
            sceneShader.setVec3(p + "color", gPointLights[i].color);
            sceneShader.setFloat(p + "intensity", gPointLightsEnabled ? gPointLights[i].intensity * fl : 0.0f);
            sceneShader.setFloat(p + "constant", gPointLights[i].atten.x);
            sceneShader.setFloat(p + "linear", gPointLights[i].atten.y);
            sceneShader.setFloat(p + "quadratic", gPointLights[i].atten.z);
        }

        // Upload Spotlights
        sceneShader.setInt("uNumSpotLights", (int)gSpotLights.size());
        for (size_t i = 0; i < gSpotLights.size(); ++i) {
            std::string s = "uSpotLights[" + std::to_string(i) + "].";
            glm::vec3 worldPos = glm::vec3(sceneMat * glm::vec4(gSpotLights[i].pos, 1.0f));
            glm::vec3 worldDir = glm::normalize(glm::mat3(sceneMat) * gSpotLights[i].dir);
            sceneShader.setVec3(s + "position", worldPos);
            sceneShader.setVec3(s + "direction", worldDir);
            sceneShader.setVec3(s + "color", gSpotLights[i].color);
            sceneShader.setFloat(s + "intensity", gSpotLightsEnabled ? gSpotLights[i].intensity : 0.0f);
            sceneShader.setFloat(s + "constant", gSpotLights[i].atten.x);
            sceneShader.setFloat(s + "linear", gSpotLights[i].atten.y);
            sceneShader.setFloat(s + "quadratic", gSpotLights[i].atten.z);
            sceneShader.setFloat(s + "cutOff", std::cos(glm::radians(gSpotLights[i].innerDeg)));
            sceneShader.setFloat(s + "outerCutOff", std::cos(glm::radians(gSpotLights[i].outerDeg)));
        }

        // Opaque Geometry Pass
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        staticModel.drawOpaque(sceneShader, sceneMat);
        frontDoorModel.drawOpaque(sceneShader, sceneMat);

        // Procedural Night Skybox Pass
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDepthFunc(GL_LEQUAL);
        skyboxShader.use();
        skyboxShader.setMat4("uViewNoTrans", glm::mat4(glm::mat3(view)));
        skyboxShader.setMat4("uProjection", proj);
        skyboxShader.setVec3("uMoonDir", moonWorldDir);
        skyboxShader.setFloat("uTime", now);
        glBindVertexArray(skyboxVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glDepthFunc(GL_LESS);

        // Transparent Geometry Pass (glass, puddles, cracks, oil stains, road lines)
        if (gRenderMode == MODE_WIREFRAME)   glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else if (gRenderMode == MODE_POINTS) glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
        sceneShader.use();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        staticModel.drawTransparent(sceneShader, sceneMat);
        frontDoorModel.drawTransparent(sceneShader, sceneMat);

        // Dynamic Rain + Wind Pass
        if (gUseRain) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            rainShader.use();
            rainShader.setMat4("uView", view);
            rainShader.setMat4("uProjection", proj);
            rain.draw();
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        // Update title bar HUD twice per second
        titleTimer += dt;
        if (titleTimer > 0.4f) {
            const char* modeStr[] = { "Smooth", "Wireframe", "Points", "Flat" };
            std::ostringstream oss;
            oss << "Abandoned Gas Station | Mode: " << modeStr[gRenderMode]
                << " | Shadows:" << (gUseShadows ? "ON" : "OFF")
                << " | Fog:" << (gUseFog ? "ON" : "OFF")
                << " | Rain:" << (gUseRain ? "ON" : "OFF")
                << " | Wind:" << (gUseWind ? "ON" : "OFF")
                << " | Collide:" << (gUseCollision ? "ON" : "OFF")
                << (gCameraTour ? " | [TOUR]" : "");
            glfwSetWindowTitle(window, oss.str().c_str());
            titleTimer = 0.0f;
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    staticModel.cleanup();
    frontDoorModel.cleanup();
    rain.cleanup();
    glDeleteVertexArrays(1, &skyboxVAO);
    glDeleteTextures(1, &shadowMap);
    glDeleteFramebuffers(1, &shadowFBO);
    glfwTerminate();
    return 0;
}