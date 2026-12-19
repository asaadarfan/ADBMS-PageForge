#pragma once

#include <cstdint>
#include <set>
#include <unordered_map>
#include <utility>

#include "pageforge/replacement_policy.h"

namespace pageforge {

// LRU-2 (LRU-K with K = 2), following the brief's rules:
//  - Keep the last 2 access times of each resident page. Time is the 0-based
//    index of the access in the trace (one tick per RecordAccess call).
//  - Pages with fewer than 2 accesses are evicted first, the one with the
//    earliest first access going first.
//  - Otherwise evict the page whose second most recent access is the oldest.
//  - History is deleted when a page is evicted.
//
// Two ordered sets make every call O(log n):
//   once_  : pages with 1 access,   ordered by that access time
//   twice_ : pages with 2+ accesses, ordered by second most recent access
class Lru2Policy : public ReplacementPolicy {
 public:
  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return history_.size(); }
  std::string Name() const override { return "lru2"; }

  // For tests: the current logical time (number of accesses recorded).
  std::uint64_t Now() const { return now_; }

 private:
  struct History {
    std::uint64_t last = 0;      // most recent access time
    std::uint64_t prev = 0;      // second most recent access time
    bool has_prev = false;       // false while the page has only 1 access
  };
  using Entry = std::pair<std::uint64_t, PageId>;  // (sort time, page)

  std::uint64_t now_ = 0;
  std::unordered_map<PageId, History> history_;
  std::set<Entry> once_;
  std::set<Entry> twice_;
};

}  // namespace pageforge
