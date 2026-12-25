#include <gtest/gtest.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "graphics/drawable.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene_graph.hpp"

// Characterisation test over SceneNode. It exists because of the seam that
// `Drawable` opened (#77): the scene graph used to hold a `Shape`, whose
// members allocate GL objects in their constructors, so no node could be built
// without a live context and none of this was reachable.
//
// It pins the traversal: the accumulated transforms, the painter's layer, the
// sibling order (#29) and the node path.

namespace {

// The whole reason a test can exist here: a drawable that draws nothing and
// touches no GL. It records the world matrix it was painted with, in call
// order, so the draw sequence becomes observable.
class RecordingDrawable : public Drawable {
 public:
  RecordingDrawable(std::string name, const RectF& bounds,
                    std::vector<std::string>& log)
      : name_(std::move(name)), bounds_(bounds), log_(log) {}

  void Draw(const glm::mat4& model) const override {
    log_.push_back(name_ + "@" + std::to_string(static_cast<int>(model[3][0])));
  }

  [[nodiscard]] const RectF& LocalBounds() const override { return bounds_; }

  [[nodiscard]] DrawableKind Kind() const override {
    return DrawableKind::kNone;
  }

 private:
  std::string name_;
  RectF bounds_;
  std::vector<std::string>& log_;
};

std::shared_ptr<SceneNode> MakeNode(const std::string& name,
                                    std::vector<std::string>& log,
                                    const RectF& bounds = RectF(0.0F, 1.0F,
                                                                0.0F, 1.0F)) {
  return std::make_shared<SceneNode>(
      name, std::make_unique<RecordingDrawable>(name, bounds, log));
}

// Claims to be text and nothing more; the style rule asks no more of it.
class TextKind : public Drawable {
 public:
  void Draw(const glm::mat4& /*model*/) const override {}

  [[nodiscard]] const RectF& LocalBounds() const override { return bounds_; }

  [[nodiscard]] DrawableKind Kind() const override {
    return DrawableKind::kText;
  }

 private:
  RectF bounds_;
};

// Two boxes with a gap between them, in one drawable.
class TwoBoxes : public Drawable {
 public:
  void Draw(const glm::mat4& /*model*/) const override {}

  [[nodiscard]] const RectF& LocalBounds() const override { return bounds_; }

  [[nodiscard]] std::span<const RectF> Boxes() const override { return boxes_; }

  [[nodiscard]] DrawableKind Kind() const override {
    return DrawableKind::kBoxes;
  }

 private:
  RectF bounds_{0.0F, 5.0F, 0.0F, 1.0F};
  std::vector<RectF> boxes_{{0.0F, 1.0F, 0.0F, 1.0F}, {4.0F, 5.0F, 0.0F, 1.0F}};
};

glm::mat4 ShiftedBy(float x_offset) {
  return glm::translate(glm::mat4(1.0F), glm::vec3(x_offset, 0.0F, 0.0F));
}

}  // namespace

// --- The draw order ---

// Siblings of one layer are painted in the order they were added, so the first
// child sits furthest back and the last one on top (#29). The stack pushes them
// back to front for exactly this reason.
TEST(SceneNodeCharacterisation, SiblingsOfOneLayerKeepTheirOrder) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.AddChild(MakeNode("first", log));
  root.AddChild(MakeNode("second", log));
  root.AddChild(MakeNode("third", log));

  root.Draw();

  ASSERT_EQ(log.size(), 3U);
  EXPECT_EQ(log[0], "first@0");
  EXPECT_EQ(log[1], "second@0");
  EXPECT_EQ(log[2], "third@0");
}

// Depth first: a subtree gets painted whole before the next sibling starts, so
// a later sibling covers an earlier one's children too.
TEST(SceneNodeCharacterisation, ASubtreeIsPaintedBeforeTheNextSibling) {
  std::vector<std::string> log;
  SceneNode root("root");
  auto branch = MakeNode("branch", log);
  branch->AddChild(MakeNode("branch_child", log));
  root.AddChild(branch);
  root.AddChild(MakeNode("later", log));

  root.Draw();

  ASSERT_EQ(log.size(), 3U);
  EXPECT_EQ(log[0], "branch@0");
  EXPECT_EQ(log[1], "branch_child@0");
  EXPECT_EQ(log[2], "later@0");
}

// The layer beats the tree position, and that part does hold: a lower layer is
// painted first however deep in the hierarchy it sits.
TEST(SceneNodeCharacterisation, LowerLayersAreDrawnFirst) {
  std::vector<std::string> log;
  SceneNode root("root");
  auto high = MakeNode("high", log);
  high->SetDrawLayer(10);
  auto low = MakeNode("low", log);
  low->SetDrawLayer(-5);
  root.AddChild(high);
  root.AddChild(low);

  root.Draw();

  ASSERT_EQ(log.size(), 2U);
  EXPECT_EQ(log[0], "low@0");
  EXPECT_EQ(log[1], "high@0");
}

// A node without geometry takes part in no draw call, but its transform still
// reaches its children.
TEST(SceneNodeCharacterisation, ContainerNodesTransformButDoNotDraw) {
  std::vector<std::string> log;
  SceneNode root("root");
  auto container = std::make_shared<SceneNode>("container");
  container->SetModelMatrix(ShiftedBy(7.0F));
  container->AddChild(MakeNode("child", log));
  root.AddChild(container);

  root.Draw();

  ASSERT_EQ(log.size(), 1U);
  EXPECT_EQ(log[0], "child@7");
}

// The transforms accumulate down the chain, parent before child.
TEST(SceneNodeCharacterisation, TransformsAccumulateAlongTheChain) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.SetModelMatrix(ShiftedBy(1.0F));
  auto middle = std::make_shared<SceneNode>("middle");
  middle->SetModelMatrix(ShiftedBy(10.0F));
  middle->AddChild(MakeNode("leaf", log));
  root.AddChild(middle);

  root.Draw();

  ASSERT_EQ(log.size(), 1U);
  EXPECT_EQ(log[0], "leaf@11");
}

// --- The bounding box ---

TEST(SceneNodeCharacterisation, WorldBoundsSpanTheWholeSubtree) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.AddChild(MakeNode("left", log, RectF(0.0F, 2.0F, 0.0F, 2.0F)));
  auto shifted = MakeNode("right", log, RectF(0.0F, 2.0F, 0.0F, 2.0F));
  shifted->SetModelMatrix(ShiftedBy(10.0F));
  root.AddChild(shifted);

  const auto bounds = root.WorldBounds();

  ASSERT_TRUE(bounds.has_value());
  EXPECT_FLOAT_EQ(bounds->Left(), 0.0F);
  EXPECT_FLOAT_EQ(bounds->Right(), 12.0F);
  EXPECT_FLOAT_EQ(bounds->Bottom(), 0.0F);
  EXPECT_FLOAT_EQ(bounds->Top(), 2.0F);
}

// A zero-extent box counts as no geometry, so a tree of such nodes reports
// nothing rather than a box at the origin.
TEST(SceneNodeCharacterisation, EmptyBoxesContributeNoBounds) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.AddChild(MakeNode("flat", log, RectF(0.0F, 0.0F, 0.0F, 0.0F)));

  EXPECT_FALSE(root.WorldBounds().has_value());
}

TEST(SceneNodeCharacterisation, ANodeWithoutGeometryReportsNoBounds) {
  SceneNode root("root");
  root.AddChild(std::make_shared<SceneNode>("container"));

  EXPECT_FALSE(root.WorldBounds().has_value());
}

// --- What a point hits ---

constexpr glm::vec2 kInside{0.5F, 0.5F};

TEST(SceneNodeHit, TheLastPaintedNodeOfALayerIsHit) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.AddChild(MakeNode("first", log));
  root.AddChild(MakeNode("second", log));

  const auto hit = root.TopmostAt(kInside);

  ASSERT_TRUE(hit.has_value());
  EXPECT_EQ(hit->node->GetNodeName(), "second");
}

TEST(SceneNodeHit, AHigherLayerBeatsALaterNode) {
  std::vector<std::string> log;
  SceneNode root("root");
  const auto high = MakeNode("high", log);
  high->SetDrawLayer(10);
  root.AddChild(high);
  root.AddChild(MakeNode("later", log));

  const auto hit = root.TopmostAt(kInside);

  ASSERT_TRUE(hit.has_value());
  EXPECT_EQ(hit->node, high.get());
}

TEST(SceneNodeHit, TheHitNamesTheBoxAndFollowsTheTransform) {
  SceneNode root("root");
  root.SetModelMatrix(ShiftedBy(10.0F));
  root.AddChild(
      std::make_shared<SceneNode>("boxes", std::make_unique<TwoBoxes>()));

  const auto hit = root.TopmostAt({14.5F, 0.5F});

  ASSERT_TRUE(hit.has_value());
  EXPECT_EQ(hit->box, 1U);
}

TEST(SceneNodeHit, TheGapBetweenTwoBoxesHitsWhatLiesBehind) {
  std::vector<std::string> log;
  SceneNode root("root");
  const auto behind = MakeNode("behind", log, RectF(0.0F, 5.0F, 0.0F, 1.0F));
  root.AddChild(behind);
  root.AddChild(
      std::make_shared<SceneNode>("boxes", std::make_unique<TwoBoxes>()));

  const auto hit = root.TopmostAt({2.5F, 0.5F});

  ASSERT_TRUE(hit.has_value());
  EXPECT_EQ(hit->node, behind.get());
}

TEST(SceneNodeHit, NothingIsHitBesideTheGeometry) {
  std::vector<std::string> log;
  SceneNode root("root");
  root.AddChild(MakeNode("flat", log, RectF()));
  root.AddChild(MakeNode("box", log));

  EXPECT_FALSE(root.TopmostAt({3.0F, 0.0F}).has_value());
  EXPECT_FALSE(SceneNode("empty").TopmostAt({0.0F, 0.0F}).has_value());
}

// --- The node path ---

TEST(SceneNodeCharacterisation, NodePathJoinsTheNamesFromTheRoot) {
  std::vector<std::string> log;
  SceneNode root("root");
  auto branch = std::make_shared<SceneNode>("branch");
  auto leaf = MakeNode("leaf", log);
  branch->AddChild(leaf);
  root.AddChild(branch);

  const auto path = FindNodePath(root, *leaf);

  ASSERT_TRUE(path.has_value());
  EXPECT_EQ(*path, "root/branch/leaf");
}

TEST(SceneNodeCharacterisation, NodePathIsEmptyForAStranger) {
  SceneNode root("root");
  const SceneNode stranger("stranger");

  EXPECT_FALSE(FindNodePath(root, stranger).has_value());
}

// --- The style a group hands down ---

TEST(SceneNodeStyle, AGroupHandsItsStyleToAMemberWithoutOne) {
  std::vector<std::string> log;
  SceneNode entry("entry");
  entry.SetStyleId("category 1");
  const auto piece = MakeNode("piece", log);

  const SceneNode* handed_down = HandedDownStyleSource(entry, nullptr);

  EXPECT_EQ(StyleSource(*piece, handed_down), &entry);
}

TEST(SceneNodeStyle, AMemberNamingItsOwnStyleKeepsIt) {
  std::vector<std::string> log;
  SceneNode entry("entry");
  entry.SetStyleId("category 1");
  const auto piece = MakeNode("piece", log);
  piece->SetStyleId("category 2");

  EXPECT_EQ(StyleSource(*piece, HandedDownStyleSource(entry, nullptr)),
            piece.get());
}

// The print area draws a frame in its own style; everything inside it would
// otherwise claim that style too.
TEST(SceneNodeStyle, ADrawingNodeKeepsItsStyleToItself) {
  std::vector<std::string> log;
  const auto print_area = MakeNode("print area", log);
  print_area->SetStyleId("print area");

  EXPECT_EQ(HandedDownStyleSource(*print_area, nullptr), nullptr);
}

TEST(SceneNodeStyle, TextTakesNoStyleFromItsGroup) {
  SceneNode entry("entry");
  entry.SetStyleId("category 1");
  const SceneNode label("label", std::make_unique<TextKind>());

  EXPECT_EQ(StyleSource(label, HandedDownStyleSource(entry, nullptr)), nullptr);
}

TEST(SceneNodeStyle, AGroupWithoutAStylePassesOnWhatItReceived) {
  SceneNode entry("entry");
  entry.SetStyleId("category 1");
  const SceneNode group("group");

  EXPECT_EQ(HandedDownStyleSource(group, &entry), &entry);
}
