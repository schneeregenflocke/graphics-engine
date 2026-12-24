#include <gtest/gtest.h>
#include <png.h>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <random>
#include <span>
#include <string>
#include <system_error>
#include <vector>

#include "graphics/png_writer.hpp"

namespace {

std::filesystem::path TempPng(const std::string& name) {
  return std::filesystem::temp_directory_path() / name;
}

std::vector<unsigned char> ReadRgba(const std::filesystem::path& file) {
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  if (png_image_begin_read_from_file(&image, file.c_str()) == 0) {
    return {};
  }
  image.format = PNG_FORMAT_RGBA;
  std::vector<unsigned char> pixels(PNG_IMAGE_SIZE(image));
  if (png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr) == 0) {
    return {};
  }
  return pixels;
}

// Two rows of three pixels, each byte distinct, so a swapped row shows.
std::vector<unsigned char> TwoRows() {
  std::vector<unsigned char> pixels(std::size_t{2} * 3 *
                                    png_io::kBytesPerPixel);
  for (std::size_t index = 0; index < pixels.size(); ++index) {
    pixels[index] = static_cast<unsigned char>(index);
  }
  return pixels;
}

// A square image zlib cannot make small.
std::vector<unsigned char> Noise(std::size_t side) {
  std::vector<unsigned char> pixels(side * side * png_io::kBytesPerPixel);
  std::mt19937 generator;
  std::ranges::generate(
      pixels, [&generator] { return static_cast<unsigned char>(generator()); });
  return pixels;
}

}  // namespace

TEST(PngWriterTest, WritesTheRowsTopDownAsGiven) {
  const auto file = TempPng("png_writer_round_trip.png");
  const std::vector<unsigned char> pixels = TwoRows();

  ASSERT_TRUE(png_io::WriteRgbaPng(file.c_str(), std::span(pixels),
                                   {.width = 3, .height = 2}));

  EXPECT_EQ(ReadRgba(file), pixels);
  std::filesystem::remove(file);
}

TEST(PngWriterTest, ReportsEveryWrittenRow) {
  const auto file = TempPng("png_writer_progress.png");
  const std::vector<unsigned char> pixels = TwoRows();
  std::vector<std::size_t> reported;

  ASSERT_TRUE(png_io::WriteRgbaPng(file.c_str(), std::span(pixels),
                                   {.width = 3, .height = 2},
                                   [&reported](std::size_t rows_written) {
                                     reported.push_back(rows_written);
                                     return true;
                                   }));

  EXPECT_EQ(reported, (std::vector<std::size_t>{1, 2}));
  std::filesystem::remove(file);
}

TEST(PngWriterTest, AnObserverSayingStopAbandonsTheFile) {
  const auto file = TempPng("png_writer_abandoned.png");
  const std::vector<unsigned char> pixels = TwoRows();

  EXPECT_FALSE(png_io::WriteRgbaPng(file.c_str(), std::span(pixels),
                                    {.width = 3, .height = 2},
                                    [](std::size_t) { return false; }));
  std::filesystem::remove(file);
}

TEST(PngWriterTest, AFileThatDoesNotOpenTellsTheSystemsReason) {
  const std::vector<unsigned char> pixels = TwoRows();

  const auto written =
      png_io::WriteRgbaPng(TempPng("no_such_directory/a.png").c_str(),
                           std::span(pixels), {.width = 3, .height = 2});

  ASSERT_FALSE(written);
  EXPECT_EQ(written.error(), std::generic_category().message(ENOENT));
}

// A small image fits into the stdio buffer whole, so the disk says no at the
// closing flush alone; a large one runs into it while libpng still writes.
TEST(PngWriterTest, AFullDiskTellsTheSystemsReason) {
  const std::filesystem::path full_disk = "/dev/full";
  if (!std::filesystem::exists(full_disk)) {
    GTEST_SKIP() << "this system carries no " << full_disk;
  }
  for (const std::size_t side : {2, 500}) {
    const std::vector<unsigned char> pixels = Noise(side);

    const auto written = png_io::WriteRgbaPng(
        full_disk.c_str(), std::span(pixels), {.width = side, .height = side});

    ASSERT_FALSE(written) << side;
    EXPECT_EQ(written.error(), std::generic_category().message(ENOSPC)) << side;
  }
}

// libpng's png_check_IHDR refuses a side beyond PNG_USER_WIDTH_MAX and
// PNG_USER_HEIGHT_MAX, 1000000 in pnglibconf.h, on writing as on reading.
TEST(PngWriterTest, LibpngWritesARowAtItsUserWidthLimit) {
  const auto file = TempPng("png_writer_width_limit.png");
  const std::vector<unsigned char> row(std::size_t{1000000} *
                                       png_io::kBytesPerPixel);

  EXPECT_TRUE(png_io::WriteRgbaPng(file.c_str(), std::span(row),
                                   {.width = 1000000, .height = 1}));
  std::filesystem::remove(file);
}

TEST(PngWriterTest, LibpngRefusesARowBeyondItsUserWidthLimit) {
  const auto file = TempPng("png_writer_beyond_width_limit.png");
  const std::vector<unsigned char> row(std::size_t{1000001} *
                                       png_io::kBytesPerPixel);

  const auto written = png_io::WriteRgbaPng(file.c_str(), std::span(row),
                                            {.width = 1000001, .height = 1});

  ASSERT_FALSE(written);
  EXPECT_EQ(written.error(), "Invalid IHDR data");
  std::filesystem::remove(file);
}

TEST(PngWriterTest, FitsPngLimitsFollowsLibpngsUserLimits) {
  EXPECT_TRUE(png_io::FitsPngLimits(1000000, 1000000));
  EXPECT_FALSE(png_io::FitsPngLimits(1000001, 1));
  EXPECT_FALSE(png_io::FitsPngLimits(1, 1000001));
  EXPECT_FALSE(png_io::FitsPngLimits(0, 1));
}
