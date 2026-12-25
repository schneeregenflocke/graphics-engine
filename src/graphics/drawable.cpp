#include "drawable.hpp"

#include <span>

#include "rect.hpp"

Drawable::~Drawable() = default;

std::span<const RectF> Drawable::Boxes() const { return {&LocalBounds(), 1}; }
