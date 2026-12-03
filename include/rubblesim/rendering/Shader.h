#pragma once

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

private:
  explicit Shader(unsigned int program);

  unsigned int program = 0;
};

} // namespace rubblesim
