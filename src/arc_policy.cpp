#include "pageforge/arc_policy.h"

#include <algorithm>
#include <stdexcept>

namespace pageforge {

// ---------------- PageList ----------------

void ArcPolicy::PageList::PushMru(PageId page) {
  order_.push_front(page);
  pos_[page] = order_.begin();
}

bool ArcPolicy::PageList::Erase(PageId page) {
  auto it = pos_.find(page);
  if (it == pos_.end()) {
    return false;
  }
  order_.erase(it->second);
  pos_.erase(it);
  return true;
}

PageId ArcPolicy::PageList::PopLru() {
  PageId page = order_.back();
  order_.pop_back();
  pos_.erase(page);
  return page;
}

std::vector<PageId> ArcPolicy::PageList::Pages() const {
  return std::vector<PageId>(order_.rbegin(), order_.rend());
}

// ---------------- ArcPolicy ----------------

ArcPolicy::ArcPolicy(std::size_t frames) : c_(frames) {
  if (frames == 0) {
    throw std::invalid_argument("ArcPolicy needs at least one frame");
  }
}

void ArcPolicy::OnMiss(PageId page) {
  victim_.reset();
  drop_t1_lru_ = false;

  if (t1_.Contains(page) || t2_.Contains(page)) {
    miss_kind_ = MissKind::kNone;  // not a miss for ARC; nothing to prepare
    return;
  }

  const double c = static_cast<double>(c_);
  const double b1 = static_cast<double>(b1_.Size());
  const double b2 = static_cast<double>(b2_.Size());

  if (b1_.Contains(page)) {
    // Case II: recency is paying off, grow T1's target.
    miss_kind_ = MissKind::kInB1;
    p_ = std::min(p_ + std::max(b2 / b1, 1.0), c);
    return;
  }

  if (b2_.Contains(page)) {
    // Case III: frequency is paying off, shrink T1's target.
    miss_kind_ = MissKind::kInB2;
    p_ = std::max(p_ - std::max(b1 / b2, 1.0), 0.0);
    return;
  }

  // Case IV: a completely new page.
  miss_kind_ = MissKind::kNew;
  const std::size_t l1 = t1_.Size() + b1_.Size();
  const std::size_t total = l1 + t2_.Size() + b2_.Size();
  if (l1 == c_) {
    // IV-A
    if (t1_.Size() < c_) {
      b1_.PopLru();  // then REPLACE (in Evict)
    } else {
      drop_t1_lru_ = true;  // B1 is empty: the LRU of T1 leaves for good
    }
  } else if (total >= c_) {
    // IV-B
    if (total == 2 * c_) {
      b2_.PopLru();  // then REPLACE (in Evict)
    }
  }
  // Otherwise the cache is not full yet and nothing is replaced.
}

PageId ArcPolicy::Evict() {
  if (Size() == 0) {
    throw std::logic_error("ArcPolicy::Evict called with no resident pages");
  }

  if (drop_t1_lru_) {
    victim_ = t1_.Lru();
    victim_dest_ = Destination::kDrop;
    return *victim_;
  }

  // REPLACE(x, p)
  const double t1 = static_cast<double>(t1_.Size());
  const bool x_in_b2 = (miss_kind_ == MissKind::kInB2);
  const bool take_t1 =
      !t1_.Empty() && (t1 > p_ || (x_in_b2 && t1 == p_));
  if (take_t1 || t2_.Empty()) {
    victim_ = t1_.Lru();
    victim_dest_ = Destination::kB1;
  } else {
    victim_ = t2_.Lru();
    victim_dest_ = Destination::kB2;
  }
  return *victim_;
}

void ArcPolicy::Remove(PageId page) {
  const bool from_t1 = t1_.Erase(page);
  const bool from_t2 = !from_t1 && t2_.Erase(page);
  if (!from_t1 && !from_t2) {
    return;
  }

  if (victim_ && *victim_ == page) {
    // Normal eviction chosen by Evict(): the page becomes a ghost (or is
    // dropped in case IV-A).
    if (victim_dest_ == Destination::kB1) {
      b1_.PushMru(page);
    } else if (victim_dest_ == Destination::kB2) {
      b2_.PushMru(page);
    }
    victim_.reset();
  }
  // A Remove that did not come from Evict() simply forgets the page.
}

void ArcPolicy::RecordAccess(PageId page) {
  // Case I: hit in T1 or T2 -> MRU of T2.
  if (t1_.Erase(page) || t2_.Erase(page)) {
    t2_.PushMru(page);
    return;
  }

  // Load after a miss. Cases II and III: the ghost comes back into T2.
  if (b1_.Erase(page) || b2_.Erase(page)) {
    t2_.PushMru(page);
  } else {
    // Case IV: a new page enters T1.
    t1_.PushMru(page);
  }
  miss_kind_ = MissKind::kNone;
  drop_t1_lru_ = false;
}

}  // namespace pageforge
