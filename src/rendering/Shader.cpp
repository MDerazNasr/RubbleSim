#include "rubblesim/rendering/Shader.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

namespace {

// Returns the whole file as text, or nothing if it cannot be opened.
std::optional<std::string> readFile(const std::filesystem::path &path) {
  std::ifstream file(path);
  if (!file) {
    std::cerr << "Cannot open shader file: " << path << "\n";
    return std::nullopt;
  }
  std::stringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

// Compiles one shader stage. Returns 0 and prints the log on failure.
unsigned int compileStage(GLenum stage, const std::string &source,
                          const std::filesystem::path &path) {
  const unsigned int shader = glCreateShader(stage);
  const char *text = source.c_str();
  glShaderSource(shader, 1, &text, nullptr);
  glCompileShader(shader);

  int succeeded = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &succeeded);
  if (succeeded == GL_FALSE) {
    char log[1024];
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    std::cerr << "Shader compilation failed in " << path << ":\n" << log;
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}

} // namespace

namespace rubblesim {

std::optional<Shader>
Shader::fromFiles(const std::filesystem::path &vertexPath,
                  const std::filesystem::path &fragmentPath) {
  const std::optional<std::string> vertexSource = readFile(vertexPath);
  const std::optional<std::string> fragmentSource = readFile(fragmentPath);
  if (!vertexSource || !fragmentSource) {
    return std::nullopt;
  }

  const unsigned int vertexShader =
      compileStage(GL_VERTEX_SHADER, *vertexSource, vertexPath);
  const unsigned int fragmentShader =
      compileStage(GL_FRAGMENT_SHADER, *fragmentSource, fragmentPath);
  if (vertexShader == 0 || fragmentShader == 0) {
    // glDeleteShader ignores 0, so deleting both is safe.
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return std::nullopt;
  }

  const unsigned int program = glCreateProgram();
  glAttachShader(program, vertexShader);
  glAttachShader(program, fragmentShader);
  glLinkProgram(program);

  // The linked program keeps its own copy; the stage objects are not needed.
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);

  int succeeded = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &succeeded);
  if (succeeded == GL_FALSE) {
    char log[1024];
    glGetProgramInfoLog(program, sizeof(log), nullptr, log);
    std::cerr << "Shader linking failed (" << vertexPath << ", " << fragmentPath
              << "):\n"
              << log;
    glDeleteProgram(program);
    return std::nullopt;
  }

  return Shader(program);
}

Shader::Shader(unsigned int program) : program(program) {}

Shader::~Shader() {
  // glDeleteProgram ignores 0, which is what a moved-from Shader holds.
  glDeleteProgram(program);
}

Shader::Shader(Shader &&other) noexcept
    : program(std::exchange(other.program, 0)) {}

Shader &Shader::operator=(Shader &&other) noexcept {
  if (this != &other) {
    glDeleteProgram(program);
    program = std::exchange(other.program, 0);
  }
  return *this;
}

void Shader::use() const { glUseProgram(program); }

void Shader::setMat4(const char *name, const glm::mat4 &value) const {
  // GL_FALSE: don't transpose. GLM is already column-major, as OpenGL expects.
  glUniformMatrix4fv(glGetUniformLocation(program, name), 1, GL_FALSE,
                     glm::value_ptr(value));
}

void Shader::setMat3(const char *name, const glm::mat3 &value) const {
  glUniformMatrix3fv(glGetUniformLocation(program, name), 1, GL_FALSE,
                     glm::value_ptr(value));
}

void Shader::setVec3(const char *name, const glm::vec3 &value) const {
  glUniform3fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

void Shader::setFloat(const char *name, float value) const {
  glUniform1f(glGetUniformLocation(program, name), value);
}

void Shader::setInt(const char *name, int value) const {
  glUniform1i(glGetUniformLocation(program, name), value);
}

} // namespace rubblesim
