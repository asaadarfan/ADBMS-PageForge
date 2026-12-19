#include "pageforge/lru_policy.h"

#include <stdexcept>

namespace pageforge {

void LruPolicy::RecordAccess(PageId page) {
  auto it = pos_.find(page);
  if (it != pos_.end()) {
    // Hit: move the existing node to the front without reallocating it.
    order_.splice(order_.begin(), order_, it->second);
    return;
  }
  // Load: the new page is the most recent.
  order_.push_front(page);
  pos_[page] = order_.begin();
}

PageId LruPolicy::Evict() {
  if (order_.empty()) {
    throw std::logic_error("LruPolicy::Evict called with no resident pages");
  }
  return order_.back();
}

void LruPolicy::Remove(PageId page) {
  auto it = pos_.find(page);
  if (it == pos_.end()) {
    return;
  }
  order_.erase(it->second);
  pos_.erase(it);
}

}  // namespace pageforge
