#include <gtest/gtest.h>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "graphics/render_to_png.hpp"

namespace {

constexpr std::size_t kBytesPerPixel = 4;

// Rows of pixels, top row first, every channel alike, so a test reads in
// pixels.
std::vector<unsigned char> Image(
    const std::vector<std::vector<unsigned char>>& rows) {
  std::vector<unsigned char> pixels;
  for (const auto& row : rows) {
    for (const unsigned char value : row) {
      pixels.insert(pixels.end(), kBytesPerPixel, value);
    }
  }
  return pixels;
}

RgbaImage SmallImage() {
  return {
      .size = {.width = 2, .height = 3},
      .pixels = Image({{1, 2}, {3, 4}, {5, 6}}),
  };
}

bool StopAtOnce(std::size_t /*rows_written*/) { return false; }

// A directory of its own per test, gone afterwards, so a test sees every file
// an export leaves behind.
class WritePngTest : public testing::Test {
 protected:
  WritePngTest() {
    std::filesystem::remove_all(directory_);
    std::filesystem::create_directories(directory_);
  }
  ~WritePngTest() override { std::filesystem::remove_all(directory_); }

  [[nodiscard]] const std::filesystem::path& File() const { return file_; }

  void WritePreviousFile() const { std::ofstream(file_) << "previous"; }

  [[nodiscard]] std::string Content() const {
    std::ifstream stream(file_);
    return {std::istreambuf_iterator<char>(stream), {}};
  }

  [[nodiscard]] std::ptrdiff_t FileCount() const {
    return std::ranges::distance(
        std::filesystem::directory_iterator(directory_));
  }

 private:
  std::filesystem::path directory_ =
      std::filesystem::path(testing::TempDir()) /
      testing::UnitTest::GetInstance()->current_test_info()->name();
  std::filesystem::path file_ = directory_ / "page.png";
};

}  // namespace

// GL reads a tile back bottom row first; the image runs top row first.
TEST(PlaceTileFlippedTest, PutsTheBottomTileRowIntoTheBottomImageRow) {
  std::vector<unsigned char> image = Image({{0, 0, 0}, {0, 0, 0}, {0, 0, 0}});
  const std::vector<unsigned char> tile = Image({{1, 2}, {3, 4}});

  render_to_png_detail::PlaceTileFlipped(image, {.width = 3, .height = 3}, tile,
                                         {.width = 2, .height = 2},
                                         {.left = 1, .bottom = 0});

  EXPECT_EQ(image, Image({{0, 0, 0}, {0, 3, 4}, {0, 1, 2}}));
}

TEST(PlaceTileFlippedTest, ATileAboveTheBottomLandsHigherUp) {
  std::vector<unsigned char> image = Image({{0, 0}, {0, 0}, {0, 0}});
  const std::vector<unsigned char> tile = Image({{5, 6}});

  render_to_png_detail::PlaceTileFlipped(image, {.width = 2, .height = 3}, tile,
                                         {.width = 2, .height = 1},
                                         {.left = 0, .bottom = 2});

  EXPECT_EQ(image, Image({{5, 6}, {0, 0}, {0, 0}}));
}

TEST_F(WritePngTest, WritesTheImageAndForwardsTheRows) {
  std::size_t rows = 0;

  const auto error =
      WritePng(File(), SmallImage(), [&rows](std::size_t rows_written) {
        rows = rows_written;
        return true;
      });

  EXPECT_EQ(error, std::nullopt);
  EXPECT_EQ(rows, 3U);
  EXPECT_TRUE(std::filesystem::exists(File()));
  EXPECT_EQ(FileCount(), 1);
}

// A stopped export leaves no half image behind that looks like a finished one.
TEST_F(WritePngTest, AnUnfinishedFileGoesAway) {
  const auto error = WritePng(File(), SmallImage(), StopAtOnce);

  EXPECT_NE(error, std::nullopt);
  EXPECT_EQ(FileCount(), 0);
}

TEST_F(WritePngTest, AStoppedExportKeepsThePreviousFile) {
  WritePreviousFile();

  EXPECT_NE(WritePng(File(), SmallImage(), StopAtOnce), std::nullopt);

  EXPECT_EQ(Content(), "previous");
  EXPECT_EQ(FileCount(), 1);
}

TEST_F(WritePngTest, AFinishedExportReplacesThePreviousFile) {
  WritePreviousFile();

  EXPECT_EQ(WritePng(File(), SmallImage()), std::nullopt);

  EXPECT_NE(Content(), "previous");
  EXPECT_EQ(FileCount(), 1);
}

TEST_F(WritePngTest, AWriteProtectedFileStays) {
  WritePreviousFile();
  std::filesystem::permissions(File(), std::filesystem::perms::owner_read);
  if (std::ofstream(File(), std::ios::app).is_open()) {
    GTEST_SKIP() << "this user writes to write-protected files";
  }

  EXPECT_EQ(WritePng(File(), SmallImage()),
            "Cannot write " + File().string() + ": " +
                std::generic_category().message(EACCES));

  EXPECT_EQ(Content(), "previous");
}

TEST_F(WritePngTest, TheErrorNamesTheFileAndTheSystemsReason) {
  const std::string file = File().parent_path() / "missing" / "page.png";

  EXPECT_EQ(
      WritePng(file, SmallImage()),
      "Cannot write " + file + ": " + std::generic_category().message(ENOENT));
}

TEST_F(WritePngTest, ADirectoryIsNoFileToReplace) {
  const std::string directory = File().parent_path();

  EXPECT_EQ(WritePng(directory, SmallImage()),
            "Cannot write " + directory + ": " +
                std::generic_category().message(EISDIR));
}

TEST_F(WritePngTest, WritesThroughASymbolicLink) {
  WritePreviousFile();
  const std::filesystem::path link = File().parent_path() / "link.png";
  std::filesystem::create_symlink(File(), link);

  EXPECT_EQ(WritePng(link, SmallImage()), std::nullopt);

  EXPECT_TRUE(std::filesystem::is_symlink(link));
  EXPECT_NE(Content(), "previous");
}
