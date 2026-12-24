#ifndef UNICODE_HPP
#define UNICODE_HPP

// Single entry point for the ICU headers used by the text renderer, mirroring
// freetype.hpp. ICU (https://icu.unicode.org/) provides the Unicode handling in
// utf8_codec.cpp: UTF-8 decoding and NFC normalisation.
//   - utypes.h      — UErrorCode, the U_SUCCESS/U_FAILURE macros
//   - umachine.h    — UChar32
//   - unistr.h      — icu::UnicodeString
//   - stringpiece.h — icu::StringPiece (UnicodeString::fromUTF8 argument)
//   - normalizer2.h — icu::Normalizer2 (NFC)
//
// The export pragmas say that this is the entry point: whoever includes this
// header has included the ICU headers below, and the include check asks for no
// second spelling of them.
#include <unicode/normalizer2.h>  // IWYU pragma: export
#include <unicode/stringpiece.h>  // IWYU pragma: export
#include <unicode/umachine.h>     // IWYU pragma: export
#include <unicode/unistr.h>       // IWYU pragma: export
#include <unicode/utypes.h>       // IWYU pragma: export

#endif  // UNICODE_HPP
