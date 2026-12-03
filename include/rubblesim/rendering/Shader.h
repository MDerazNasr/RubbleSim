#pragma once

#include <glm/mat4x4.hpp>

#include <filesystem>
#include <optional>

namespace rubblesim {

// Owns one linked OpenGL shader program. The program is deleted when the Shader
// is destroyed, so it must be destroyed while the OpenGL context still exists.
//
// A Shader can be moved but not copied: two copies would both try to delete the
// same GPU program.
class Shader {
public:
  // Reads, compiles and links a vertex and fragment shader. Prints the compiler
  // or linker log and returns nothing on failure.
  static std::optional<Shader>
  fromFiles(const std::filesystem::path &vertexPath,
            const std::filesystem::path &fragmentPath);

  ~Shader();

  Shader(const Shader &) = delete;
  Shader &operator=(const Shader &) = delete;

  Shader(Shader &&other) noexcept;
  Shader &operator=(Shader &&other) noexcept;

  // Makes this program the one used by the next draw calls.
  void use() const;

  // Sets a mat4 uniform. Call use() first. OpenGL ignores names the program
  // does not have, so a misspelt name fails silently.
  void setMat4(const char *name, const glm::mat4 &value) const;

private:
  explicit Shader(unsigned int program);

  unsigned int program = 0;
};

} // namespace rubblesim
