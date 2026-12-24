#include "child_pool.hpp"

#include <glm/ext/matrix_float4x4.hpp>
#include <memory>
#include <string>
#include <utility>

#include "scene_graph.hpp"

ChildPool::ChildPool(std::shared_ptr<SceneNode> parent)
    : parent_(std::move(parent)) {}

ChildPool::~ChildPool() { parent_->TruncateChildren(used_); }

std::shared_ptr<SceneNode> ChildPool::Next(const std::string& name) {
  std::shared_ptr<SceneNode> child = NextNode(name);
  child->SetShape(nullptr);
  return child;
}

std::shared_ptr<SceneNode> ChildPool::NextNode(const std::string& name) {
  if (used_ == parent_->GetChildren().size()) {
    parent_->AddChild(std::make_shared<SceneNode>(name));
  }
  std::shared_ptr<SceneNode> child = parent_->GetChildren()[used_];
  ++used_;
  child->SetNodeName(name);
  // The place carries on, what stood there does not: only the shape stays, for
  // its GL buffers.
  child->SetModelMatrix(glm::mat4(1.0F));
  child->SetStyleId({});
  return child;
}
