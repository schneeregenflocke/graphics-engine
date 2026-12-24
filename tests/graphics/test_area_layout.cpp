#include <gtest/gtest.h>

#include <array>

#include "graphics/area_layout.hpp"
#include "graphics/rect.hpp"

namespace {

// Two rows of 40 on a page of 100 by 80.
ProportionAreaLayout TwoRows() {
  ProportionAreaLayout layout;
  layout.SetupRowAreas(RectF(0.0F, 100.0F, 0.0F, 80.0F), 2);
  return layout;
}

}  // namespace

TEST(ProportionAreaLayoutTest, SubAreasShareTheirRow) {
  ProportionAreaLayout layout = TwoRows();

  layout.SetupSubAreas(std::array{1.0F, 2.0F, 1.0F});

  EXPECT_EQ(layout.GetSubArea(1, 0).Bottom(), 50.0F);
  EXPECT_EQ(layout.GetSubArea(1, 0).Top(), 70.0F);
  EXPECT_EQ(layout.GetSubArea(1, 0).Right(), 100.0F);
}

// Regression: the shares got divided by their sum, and 0/0 made every edge
// no number.
TEST(ProportionAreaLayoutTest, SharesOfNothingAreFlat) {
  ProportionAreaLayout layout = TwoRows();

  layout.SetupSubAreas(std::array{0.0F, 0.0F, 0.0F});

  EXPECT_EQ(layout.GetSubArea(1, 0).Bottom(), 40.0F);
  EXPECT_EQ(layout.GetSubArea(1, 0).Top(), 40.0F);
}
