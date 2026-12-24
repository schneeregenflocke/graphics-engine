#include <gtest/gtest.h>

#include <stdexcept>

#include "graphics/font.hpp"

// The library stands before the face gets opened, so a missing file has to
// release it again; the leak check of the sanitizer gate watches that.
TEST(FontTest, AFileThatIsNoFontThrows) {
  EXPECT_THROW(const Font font("no-such-font.ttf"), std::runtime_error);
}
