#include "pageforge/page_tracker.h"

namespace pageforge {

void PageTracker::Touch(PageId page, AccessType type) {
  ++accesses_;
  if (dump_ != nullptr) {
    *dump_ << page << ' ' << (type == AccessType::kWrite ? 'W' : 'R') << '\n';
  }
  if (pool_ != nullptr) {
    pool_->Access(page, type);
  }
}

}  // namespace pageforge
