#include "utf8_codec.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "unicode.hpp"

std::vector<char32_t> DecodeUtf8(const std::string& text) {
  std::vector<char32_t> code_points;
  if (text.empty()) {
    return code_points;
  }

  const icu::UnicodeString utf16 = icu::UnicodeString::fromUTF8(
      icu::StringPiece(text.data(), static_cast<std::int32_t>(text.size())));

  UErrorCode status = U_ZERO_ERROR;
  const icu::Normalizer2* nfc = icu::Normalizer2::getNFCInstance(status);
  // ICU's U_SUCCESS / U_FAILURE expand to UBool (signed char); compare against
  // 0 to get a real bool rather than relying on an implicit conversion.
  icu::UnicodeString normalized =
      (U_SUCCESS(status) != 0) ? nfc->normalize(utf16, status) : utf16;
  if (U_FAILURE(status) != 0) {
    normalized = utf16;  // fall back to the unnormalised text
  }

  code_points.reserve(static_cast<std::size_t>(normalized.countChar32()));
  for (std::int32_t index = 0; index < normalized.length();
       index = normalized.moveIndex32(index, 1)) {
    code_points.push_back(static_cast<char32_t>(normalized.char32At(index)));
  }
  return code_points;
}

std::string EncodeUtf8(const std::u32string& code_points) {
  icu::UnicodeString utf16;
  for (const char32_t code_point : code_points) {
    utf16.append(static_cast<UChar32>(code_point));
  }
  std::string text;
  utf16.toUTF8String(text);
  return text;
}
