#include "shader_objects.hpp"

#include <epoxy/gl.h>

#include <utility>

ShaderStage::ShaderStage(GLenum type) : name_(glCreateShader(type)) {}

ShaderStage::~ShaderStage() { glDeleteShader(name_); }

GLuint ShaderStage::Name() const { return name_; }

ShaderProgram::ShaderProgram() : name_(glCreateProgram()) {}

ShaderProgram::~ShaderProgram() { glDeleteProgram(name_); }

ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept
    : name_(std::exchange(other.name_, 0)) {}

ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
  if (this != &other) {
    glDeleteProgram(name_);
    name_ = std::exchange(other.name_, 0);
  }
  return *this;
}

GLuint ShaderProgram::Name() const { return name_; }
