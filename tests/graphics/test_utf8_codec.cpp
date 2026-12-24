#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "graphics/utf8_codec.hpp"

namespace {

using CodePoints = std::vector<char32_t>;

}  // namespace

TEST(DecodeUtf8Test, AnEmptyTextHasNoCodePoints) {
  EXPECT_EQ(DecodeUtf8(""), CodePoints{});
}

TEST(DecodeUtf8Test, ABaseLetterAndItsMarkFoldIntoOneCodePoint) {
  EXPECT_EQ(DecodeUtf8("a\u0308"), CodePoints{U'\u00E4'});
  EXPECT_EQ(DecodeUtf8("\u00E4"), CodePoints{U'\u00E4'});
}

TEST(DecodeUtf8Test, AMarkWithoutAPrecomposedFormStaysOnItsOwn) {
  EXPECT_EQ(DecodeUtf8("q\u0308"), (CodePoints{U'q', U'\u0308'}));
}

TEST(DecodeUtf8Test, ACodePointAboveTheBasicPlaneStaysWhole) {
  EXPECT_EQ(DecodeUtf8("a\U0001F600b"),
            (CodePoints{U'a', U'\U0001F600', U'b'}));
}

TEST(DecodeUtf8Test, AGraphemeClusterYieldsItsCodePointsInOrder) {
  EXPECT_EQ(DecodeUtf8("\U0001F469\u200D\U0001F680"),
            (CodePoints{U'\U0001F469', U'\u200D', U'\U0001F680'}));
}

TEST(DecodeUtf8Test, AMalformedByteBecomesTheReplacementCharacter) {
  EXPECT_EQ(DecodeUtf8("a\xFFz"), (CodePoints{U'a', U'\uFFFD', U'z'}));
}

TEST(EncodeUtf8Test, GivesBackWhatDecodeRead) {
  const std::string text = "Fr\u00FChling \U0001F600";
  const CodePoints decoded = DecodeUtf8(text);

  EXPECT_EQ(EncodeUtf8({decoded.begin(), decoded.end()}), text);
}
