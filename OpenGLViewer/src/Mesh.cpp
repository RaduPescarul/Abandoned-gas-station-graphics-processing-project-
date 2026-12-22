#define TINYOBJLOADER_DISABLE_FAST_FLOAT
#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "Mesh.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>

std::string Model::resolvePath(const std::string& baseDir, const std::string& relPath) {
    if (relPath.empty()) return "";
    std::string clean = relPath;
    std::replace(clean.begin(), clean.end(), '\\', '/');
    if (clean.size() > 1 && (clean[0] == '/' || clean[1] == ':')) return clean;

    std::string base = baseDir;
    std::replace(base.begin(), base.end(), '\\', '/');
    if (!base.empty() && base.back() != '/') base += '/';
    return base + clean;
}

unsigned int Model::loadTexture(const std::string& path) {
    if (path.empty()) return 0;
    auto it = textureCache.find(path);
    if (it != textureCache.end()) return it->second;

    stbi_set_flip_vertically_on_load(true);
    int w = 0, h = 0, ch = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 4);
    if (!data) {
        std::cerr << "[Texture] Failed to load: " << path << "\n";
        textureCache[path] = 0;
        return 0;
    }

    unsigned int texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(data);
    textureCache[path] = texID;
    return texID;
}

bool Model::isCollidableObject(const std::string& name) {
    static const std::vector<std::string> nonCollidePrefixes = {
        "Environment_Ground", "Road_", "Driveway_", "Parking_Asphalt",
        "Forecourt_Concrete", "GasStation_Foundation", "Decals_", "Puddle_",
        "Interior_Floor", "Interior_Ceiling", "Interior_LightFixture",
        "GasStation_Window_Front_Glass", "GasStation_Downpipe", "GasStation_MeterBox",
        "GasStation_WallLamp", "GasStation_Back_Vent", "GasStation_VentFan_Blades",
        "GasStation_Canopy_Soffit", "GasStation_Canopy_Downpipe",
        "Canopy_LightFixture", "Sign_", "Neon_", "Store_CashRegister",
        "Store_Products_Floor", "Car_Glass", "Car_Interior", "Car_Grille",
        "Car_Exhaust", "Car_Headlight", "Car_Taillight", "Car_Mirror"
    };
    for (const auto& p : nonCollidePrefixes) {
        if (name.rfind(p, 0) == 0) return false;
    }
    if (name.find("_Products") != std::string::npos ||
        name.find("_Display_") != std::string::npos ||
        name.find("_Buttons_") != std::string::npos ||
        name.find("_Holster_") != std::string::npos ||
        name.find("_Nozzle_") != std::string::npos ||
        name.find("_Hose_") != std::string::npos ||
        name.find("_Arm") != std::string::npos ||
        name.find("_Head") != std::string::npos ||
        name.find("_Lens") != std::string::npos) {
        return false;
    }
    return true;
}

bool Model::loadOBJ(const std::string& objPath, const std::string& mtlBaseDir,
    const std::unordered_set<std::string>& skipObjects) {
    tinyobj::ObjReaderConfig config;
    config.mtl_search_path = mtlBaseDir;
    config.triangulate = true;

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(objPath, config)) {
        if (!reader.Error().empty()) std::cerr << "[TinyObj Error] " << reader.Error() << "\n";
        return false;
    }
    if (!reader.Warning().empty()) {
        std::cout << "[TinyObj Warning] " << reader.Warning() << "\n";
    }

    const auto& attrib = reader.GetAttrib();
    const auto& shapes = reader.GetShapes();
    const auto& mats = reader.GetMaterials();

    // Load materials (matching Blender's PBR OBJ/MTL export conventions)
    materials.clear();
    materials.reserve(mats.size());
    for (const auto& m : mats) {
        Material mat;
        mat.name = m.name;
        mat.kd = glm::vec3(m.diffuse[0], m.diffuse[1], m.diffuse[2]);
        mat.ke = glm::vec3(m.emission[0], m.emission[1], m.emission[2]);
        mat.alpha = m.dissolve;

        // Blender exports Principled BSDF roughness into Ns as (1 - rough)^2 * 1000
        float clampedNs = std::max(0.0f, std::min(m.shininess, 1000.0f));
        mat.roughness = 1.0f - std::sqrt(clampedNs / 1000.0f);
        mat.metallic = (m.illum == 3) ? 0.95f : 0.0f;

        if (!m.diffuse_texname.empty())
            mat.albedoTex = loadTexture(resolvePath(mtlBaseDir, m.diffuse_texname));
        if (!m.bump_texname.empty())
            mat.normalTex = loadTexture(resolvePath(mtlBaseDir, m.bump_texname));
        if (!m.specular_highlight_texname.empty())
            mat.roughnessTex = loadTexture(resolvePath(mtlBaseDir, m.specular_highlight_texname));
        if (!m.reflection_texname.empty())
            mat.metallicTex = loadTexture(resolvePath(mtlBaseDir, m.reflection_texname));
        else if (!m.metallic_texname.empty())
            mat.metallicTex = loadTexture(resolvePath(mtlBaseDir, m.metallic_texname));
        if (!m.emissive_texname.empty())
            mat.emissiveTex = loadTexture(resolvePath(mtlBaseDir, m.emissive_texname));

        mat.isTransparent = (!m.alpha_texname.empty() || m.dissolve < 0.99f ||
            mat.name == "glass" || mat.name == "puddle" ||
            mat.name == "oil" || mat.name == "crack" ||
            mat.name == "road_white" || mat.name == "road_yellow");

        materials.push_back(mat);
    }

    // Build per-object meshes split by material
    objects.clear();
    for (const auto& shape : shapes) {
        if (skipObjects.count(shape.name)) continue;

        SceneObject obj;
        obj.name = shape.name;
        obj.collidable = isCollidableObject(shape.name);

        std::map<int, std::vector<Vertex>> buckets;
        size_t indexOffset = 0;

        for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); ++f) {
            int fv = shape.mesh.num_face_vertices[f];
            int matID = (f < shape.mesh.material_ids.size()) ? shape.mesh.material_ids[f] : -1;

            for (int v = 0; v < fv; ++v) {
                tinyobj::index_t idx = shape.mesh.indices[indexOffset + v];
                Vertex vert{};
                vert.pos = glm::vec3(
                    attrib.vertices[3 * idx.vertex_index + 0],
                    attrib.vertices[3 * idx.vertex_index + 1],
                    attrib.vertices[3 * idx.vertex_index + 2]
                );
                if (idx.normal_index >= 0) {
                    vert.normal = glm::vec3(
                        attrib.normals[3 * idx.normal_index + 0],
                        attrib.normals[3 * idx.normal_index + 1],
                        attrib.normals[3 * idx.normal_index + 2]
                    );
                }
                else {
                    vert.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                }
                if (idx.texcoord_index >= 0) {
                    vert.texCoord = glm::vec2(
                        attrib.texcoords[2 * idx.texcoord_index + 0],
                        attrib.texcoords[2 * idx.texcoord_index + 1]
                    );
                }
                else {
                    vert.texCoord = glm::vec2(0.0f);
                }

                obj.bounds.minB = glm::min(obj.bounds.minB, vert.pos);
                obj.bounds.maxB = glm::max(obj.bounds.maxB, vert.pos);
                buckets[matID].push_back(vert);
            }
            indexOffset += fv;
        }

        for (auto& kv : buckets) {
            if (kv.second.empty()) continue;
            SubMesh sm;
            sm.materialIndex = kv.first;
            sm.vertexCount = static_cast<GLsizei>(kv.second.size());

            glGenVertexArrays(1, &sm.vao);
            glGenBuffers(1, &sm.vbo);
            glBindVertexArray(sm.vao);
            glBindBuffer(GL_ARRAY_BUFFER, sm.vbo);
            glBufferData(GL_ARRAY_BUFFER, kv.second.size() * sizeof(Vertex), kv.second.data(), GL_STATIC_DRAW);

            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));

            glBindVertexArray(0);
            obj.subMeshes.push_back(sm);
        }

        if (!obj.subMeshes.empty()) {
            objects.push_back(std::move(obj));
        }
    }

    std::cout << "[Model] Loaded " << objPath << " (" << objects.size() << " objects, "
        << materials.size() << " materials)\n";
    return true;
}

SceneObject* Model::findObject(const std::string& name) {
    for (auto& obj : objects) {
        if (obj.name == name) return &obj;
    }
    return nullptr;
}

static void bindMaterial(const Shader& shader, const Material& mat, float emissionBoost) {
    shader.setVec3("uKd", mat.kd);
    shader.setVec3("uKe", mat.ke);
    shader.setFloat("uRoughness", mat.roughness);
    shader.setFloat("uMetallic", mat.metallic);
    shader.setFloat("uAlpha", mat.alpha);
    shader.setFloat("uEmissionBoost", emissionBoost);

    auto bindTex = [&](int unit, unsigned int tex, const char* flagName, const char* samplerName) {
        if (tex != 0) {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, tex);
            shader.setInt(flagName, 1);
            shader.setInt(samplerName, unit);
        }
        else {
            shader.setInt(flagName, 0);
        }
        };

    bindTex(0, mat.albedoTex, "uHasAlbedoMap", "uAlbedoMap");
    bindTex(1, mat.normalTex, "uHasNormalMap", "uNormalMap");
    bindTex(2, mat.roughnessTex, "uHasRoughnessMap", "uRoughnessMap");
    bindTex(3, mat.metallicTex, "uHasMetallicMap", "uMetallicMap");
    bindTex(4, mat.emissiveTex, "uHasEmissiveMap", "uEmissiveMap");
}

void Model::drawOpaque(const Shader& shader, const glm::mat4& sceneTransform) const {
    static const Material defaultMat;
    for (const auto& obj : objects) {
        glm::mat4 modelMat = sceneTransform * obj.animTransform;
        shader.setMat4("uModel", modelMat);
        for (const auto& sm : obj.subMeshes) {
            const Material& mat = (sm.materialIndex >= 0 && sm.materialIndex < (int)materials.size())
                ? materials[sm.materialIndex] : defaultMat;
            if (mat.isTransparent) continue;
            bindMaterial(shader, mat, obj.emissionBoost);
            glBindVertexArray(sm.vao);
            glDrawArrays(GL_TRIANGLES, 0, sm.vertexCount);
        }
    }
    glBindVertexArray(0);
}

void Model::drawTransparent(const Shader& shader, const glm::mat4& sceneTransform) const {
    static const Material defaultMat;
    for (const auto& obj : objects) {
        glm::mat4 modelMat = sceneTransform * obj.animTransform;
        shader.setMat4("uModel", modelMat);
        for (const auto& sm : obj.subMeshes) {
            const Material& mat = (sm.materialIndex >= 0 && sm.materialIndex < (int)materials.size())
                ? materials[sm.materialIndex] : defaultMat;
            if (!mat.isTransparent) continue;
            bindMaterial(shader, mat, obj.emissionBoost);
            glBindVertexArray(sm.vao);
            glDrawArrays(GL_TRIANGLES, 0, sm.vertexCount);
        }
    }
    glBindVertexArray(0);
}

void Model::drawDepthOnly(const Shader& depthShader, const glm::mat4& sceneTransform) const {
    for (const auto& obj : objects) {
        glm::mat4 modelMat = sceneTransform * obj.animTransform;
        depthShader.setMat4("uModel", modelMat);
        for (const auto& sm : obj.subMeshes) {
            if (sm.materialIndex >= 0 && sm.materialIndex < (int)materials.size() &&
                materials[sm.materialIndex].isTransparent) {
                continue; // Do not cast solid shadows from glass or floor decals
            }
            glBindVertexArray(sm.vao);
            glDrawArrays(GL_TRIANGLES, 0, sm.vertexCount);
        }
    }
    glBindVertexArray(0);
}

void Model::cleanup() {
    for (auto& obj : objects) {
        for (auto& sm : obj.subMeshes) {
            if (sm.vbo) glDeleteBuffers(1, &sm.vbo);
            if (sm.vao) glDeleteVertexArrays(1, &sm.vao);
        }
    }
    for (auto& kv : textureCache) {
        if (kv.second) glDeleteTextures(1, &kv.second);
    }
    objects.clear();
    materials.clear();
    textureCache.clear();
}