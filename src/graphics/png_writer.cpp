#include "png_writer.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <gsl/pointers>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

extern "C" {
#include <png.h>
#include <pnglibconf.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>
}

namespace png_io {
namespace {

// Deleter that lets a unique_ptr own a C FILE. Taking a gsl::owner makes the
// ownership transfer into fclose explicit for the analyser.
struct FileCloser {
  void operator()(gsl::owner<std::FILE*> file) const noexcept {
    (void)std::fclose(file);
  }
};

using UniqueFile = std::unique_ptr<std::FILE, FileCloser>;

// Opens `file_name` for binary writing. Returns an owning handle (null on
// failure) that the caller hands straight to a UniqueFile.
[[nodiscard]] gsl::owner<std::FILE*> OpenForWrite(const char* file_name) {
  gsl::owner<std::FILE*> file = nullptr;
#ifdef _MSC_VER
  (void)fopen_s(&file, file_name, "wb");
#else
  file = std::fopen(file_name, "wb");
#endif  // _MSC_VER
  return file;
}

std::string SystemReason(int system_error) {
  return std::generic_category().message(system_error);
}

// What libpng's error handler leaves behind before it jumps.
struct Failure {
  int system_error{0};
  std::string message;
};

constexpr std::size_t kLongestMessage = 200;

// Over a file that refuses, libpng says "Write Error" and nothing more; errno
// knows why. The text gets copied, because it may lie on the stack the jump
// takes down — into memory reserved before, because no exception may cross
// libpng.
[[noreturn]] void KeepReasonAndJump(png_structp png, png_const_charp message) {
  const int system_error = errno;
  auto& failure = *static_cast<Failure*>(png_get_error_ptr(png));
  failure.system_error = system_error;
  failure.message =
      std::string_view(message).substr(0, failure.message.capacity());
  png_longjmp(png, 1);
}

// Whether the whole image went to `file`. `failure` belongs to the caller: a
// local that changes between setjmp and the jump has no defined value after it.
[[nodiscard]] bool WriteImage(std::FILE* file,
                              std::span<const unsigned char> pixels,
                              PngImageSize size, const RowProgress& progress,
                              Failure& failure) {
  // see https://sourceforge.net/p/libpng/code/ci/master/tree/example.c#l739

  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, &failure,
                                            KeepReasonAndJump, nullptr);
  if (png == nullptr) {
    failure.message = "libpng did not start";
    return false;
  }

  png_infop info = png_create_info_struct(png);
  if (info == nullptr) {
    failure.message = "libpng did not start";
    png_destroy_write_struct(&png, nullptr);
    return false;
  }

  // The one construct libpng's contract forces on us and that has no in-code
  // fix: an error handler must not return, so ours jumps back here. Suppression
  // is scoped to exactly these two checks (see AGENTS.md, "Warnings, the
  // clang-tidy and the sanitizer gate").
  // NOLINTNEXTLINE(cert-err52-cpp,modernize-avoid-setjmp-longjmp)
  if (setjmp(png_jmpbuf(png)) != 0) {
    png_destroy_write_struct(&png, &info);
    return false;
  }

  png_init_io(png, file);

  constexpr int kBitDepth = 8;  // bits per RGBA channel
  png_set_IHDR(png, info, static_cast<png_uint_32>(size.width),
               static_cast<png_uint_32>(size.height), kBitDepth,
               PNG_COLOR_TYPE_RGB_ALPHA, PNG_INTERLACE_NONE,
               PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
  png_write_info(png, info);

  // png_write_row reads through a const pointer, so the caller's image stays
  // untouched and needs no copy; png_write_rows would want writable rows.
  const std::size_t row_bytes = size.width * kBytesPerPixel;
  for (std::size_t row = 0; row < size.height; ++row) {
    png_write_row(png, pixels.subspan(row * row_bytes, row_bytes).data());
    if (progress && !progress(row + 1)) {
      png_destroy_write_struct(&png, &info);
      failure.message = "stopped";
      return false;
    }
  }

  png_write_end(png, info);
  png_destroy_write_struct(&png, &info);
  return true;
}

}  // namespace

// The width and height tests of libpng's png_check_IHDR, which png_set_IHDR
// runs on writing as on reading. The user limits stay at libpng's build-time
// default, since nothing here calls png_set_user_limits.
bool FitsPngLimits(std::size_t width, std::size_t height) {
  // libpng's bound term by term: its row buffer margin of 48 bytes, the filter
  // byte, pixels of up to 8 bytes and one pixel of padding.
  constexpr std::size_t kMaxPaddedWidth = ((PNG_SIZE_MAX - 48 - 1) / 8) - 1;
  const std::size_t padded_width = (width + 7) & ~std::size_t{7};
  return width > 0 && height > 0 && width <= PNG_UINT_31_MAX &&
         height <= PNG_UINT_31_MAX && padded_width <= kMaxPaddedWidth &&
         width <= PNG_USER_WIDTH_MAX && height <= PNG_USER_HEIGHT_MAX;
}

std::expected<void, std::string> WriteRgbaPng(
    const char* file_name, std::span<const unsigned char> pixels,
    PngImageSize size, const RowProgress& progress) {
  const UniqueFile file(OpenForWrite(file_name));
  if (!file) {
    return std::unexpected(SystemReason(errno));
  }

  Failure failure;
  failure.message.reserve(kLongestMessage);
  if (!WriteImage(file.get(), pixels, size, progress, failure)) {
    return std::unexpected(std::ferror(file.get()) != 0
                               ? SystemReason(failure.system_error)
                               : failure.message);
  }

  // stdio may still hold the last bytes, so a full disk can show up here first.
  if (std::fflush(file.get()) != 0) {
    return std::unexpected(SystemReason(errno));
  }
  return {};
}

}  // namespace png_io
