#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include "Shader.h"

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 texCoord;
};

struct Material {
    std::string name;
    glm::vec3 kd = glm::vec3(0.8f);
    glm::vec3 ke = glm::vec3(0.0f);
    float roughness = 0.8f;
    float metallic = 0.0f;
    float alpha = 1.0f;
    bool isTransparent = false;

    unsigned int albedoTex = 0;
    unsigned int normalTex = 0;
    unsigned int roughnessTex = 0;
    unsigned int metallicTex = 0;
    unsigned int emissiveTex = 0;
};

struct SubMesh {
    unsigned int vao = 0;
    unsigned int vbo = 0;
    GLsizei vertexCount = 0;
    int materialIndex = -1;
};

struct AABB {
    glm::vec3 minB = glm::vec3(1e9f);
    glm::vec3 maxB = glm::vec3(-1e9f);
};

struct SceneObject {
    std::string name;
    std::vector<SubMesh> subMeshes;
    AABB bounds;
    bool collidable = true;
    glm::mat4 animTransform = glm::mat4(1.0f);
    float emissionBoost = 1.0f;
};

class Model {
public:
    std::vector<SceneObject> objects;
    std::vector<Material> materials;

    bool loadOBJ(const std::string& objPath, const std::string& mtlBaseDir,
        const std::unordered_set<std::string>& skipObjects = {});

    SceneObject* findObject(const std::string& name);

    void drawOpaque(const Shader& shader, const glm::mat4& sceneTransform) const;
    void drawTransparent(const Shader& shader, const glm::mat4& sceneTransform) const;
    void drawDepthOnly(const Shader& depthShader, const glm::mat4& sceneTransform) const;

    void cleanup();

private:
    std::unordered_map<std::string, unsigned int> textureCache;

    unsigned int loadTexture(const std::string& path);
    static std::string resolvePath(const std::string& baseDir, const std::string& relPath);
    static bool isCollidableObject(const std::string& name);
};