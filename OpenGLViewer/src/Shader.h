#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Shader {
public:
    unsigned int ID = 0;

    Shader() = default;
    Shader(const std::string& vertexPath, const std::string& fragmentPath);

    void use() const;
    void setInt(const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec3(const std::string& name, const glm::vec3& value) const;
    void setMat4(const std::string& name, const glm::mat4& mat) const;

private:
    static std::string loadFile(const std::string& path);
    static void checkCompileErrors(unsigned int shader, const std::string& type);
}; 
