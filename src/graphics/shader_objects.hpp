#ifndef SHADER_OBJECTS_HPP
#define SHADER_OBJECTS_HPP

#include <epoxy/gl.h>

// RAII around the two GL object names a shader program needs, so a stage that
// does not compile and a program that does not link leave nothing behind.
class ShaderStage {
 public:
  explicit ShaderStage(GLenum type);

  ~ShaderStage();

  ShaderStage(const ShaderStage&) = delete;
  ShaderStage& operator=(const ShaderStage&) = delete;
  ShaderStage(ShaderStage&&) = delete;
  ShaderStage& operator=(ShaderStage&&) = delete;

  [[nodiscard]] GLuint Name() const;

 private:
  GLuint name_{0};
};

class ShaderProgram {
 public:
  ShaderProgram();

  ~ShaderProgram();

  ShaderProgram(const ShaderProgram&) = delete;
  ShaderProgram& operator=(const ShaderProgram&) = delete;

  ShaderProgram(ShaderProgram&& other) noexcept;
  ShaderProgram& operator=(ShaderProgram&& other) noexcept;

  [[nodiscard]] GLuint Name() const;

 private:
  GLuint name_{0};
};

#endif  // SHADER_OBJECTS_HPP
