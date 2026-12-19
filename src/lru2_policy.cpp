#include "pageforge/lru2_policy.h"

#include <stdexcept>

namespace pageforge {

void Lru2Policy::RecordAccess(PageId page) {
  const std::uint64_t t = now_++;

  auto it = history_.find(page);
  if (it == history_.end()) {
    // Load: first access, so the page has fewer than 2 accesses.
    history_[page] = History{t, 0, false};
    once_.insert({t, page});
    return;
  }

  History& h = it->second;
  if (!h.has_prev) {
    // Second access: move from the "fewer than 2" group to the K = 2 group.
    once_.erase({h.last, page});
    h.prev = h.last;
    h.last = t;
    h.has_prev = true;
    twice_.insert({h.prev, page});
    return;
  }

  // Third or later access: the old most recent time becomes the second most
  // recent one.
  twice_.erase({h.prev, page});
  h.prev = h.last;
  h.last = t;
  twice_.insert({h.prev, page});
}

PageId Lru2Policy::Evict() {
  if (!once_.empty()) {
    return once_.begin()->second;  // earliest first access
  }
  if (!twice_.empty()) {
    return twice_.begin()->second;  // oldest second most recent access
  }
  throw std::logic_error("Lru2Policy::Evict called with no resident pages");
}

void Lru2Policy::Remove(PageId page) {
  auto it = history_.find(page);
  if (it == history_.end()) {
    return;
  }
  const History& h = it->second;
  if (h.has_prev) {
    twice_.erase({h.prev, page});
  } else {
    once_.erase({h.last, page});
  }
  history_.erase(it);  // history is forgotten on eviction
}

}  // namespace pageforge
