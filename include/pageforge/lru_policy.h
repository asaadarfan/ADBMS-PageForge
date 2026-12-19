#pragma once

#include <list>
#include <unordered_map>

#include "pageforge/replacement_policy.h"

namespace pageforge {

// Least Recently Used. Every access, hit or load, makes the page the most
// recent; the victim is the least recent page.
//
// A doubly linked list ordered from most recent (front) to least recent
// (back), plus a map from page to its list node, gives O(1) for every call.
class LruPolicy : public ReplacementPolicy {
 public:
  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return pos_.size(); }
  std::string Name() const override { return "lru"; }

 private:
  std::list<PageId> order_;  // front = most recent, back = least recent
  std::unordered_map<PageId, std::list<PageId>::iterator> pos_;
};

}  // namespace pageforge
