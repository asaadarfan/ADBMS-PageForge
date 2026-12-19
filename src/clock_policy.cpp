#include "pageforge/clock_policy.h"

#include <stdexcept>

namespace pageforge {

ClockPolicy::ClockPolicy(std::size_t frames) : frames_(frames) {
  if (frames == 0) {
    throw std::invalid_argument("ClockPolicy needs at least one frame");
  }
  for (std::size_t i = 0; i < frames; ++i) {
    free_frames_.insert(i);
  }
}

void ClockPolicy::RecordAccess(PageId page) {
  auto it = frame_of_.find(page);
  if (it != frame_of_.end()) {
    // Hit: give the page a second chance.
    frames_[it->second].ref = true;
    return;
  }

  // Load into a free frame: the evicted frame if there was an eviction,
  // otherwise the lowest-numbered free frame (0, 1, 2, ...).
  if (free_frames_.empty()) {
    throw std::logic_error("ClockPolicy: load with no free frame");
  }
  std::size_t f = *free_frames_.begin();
  if (victim_frame_ && free_frames_.count(*victim_frame_) != 0) {
    f = *victim_frame_;
  }
  free_frames_.erase(f);

  frames_[f] = Frame{true, page, true};
  frame_of_[page] = f;

  if (victim_frame_ && *victim_frame_ == f) {
    // The new page took the victim's frame: the hand moves one step past it.
    hand_ = f;
    Advance();
    victim_frame_.reset();
  }
}

PageId ClockPolicy::Evict() {
  if (frame_of_.empty()) {
    throw std::logic_error("ClockPolicy::Evict called with no resident pages");
  }
  // Terminates within two sweeps: the first sweep clears every bit it passes.
  while (true) {
    Frame& fr = frames_[hand_];
    if (!fr.used) {
      Advance();  // only possible if Evict is called before the pool is full
      continue;
    }
    if (fr.ref) {
      fr.ref = false;
      Advance();
      continue;
    }
    // Bit is 0: this is the victim. The hand stays on its frame until the
    // new page is loaded there.
    return fr.page;
  }
}

void ClockPolicy::Remove(PageId page) {
  auto it = frame_of_.find(page);
  if (it == frame_of_.end()) {
    return;
  }
  std::size_t f = it->second;
  frames_[f] = Frame{};
  free_frames_.insert(f);
  frame_of_.erase(it);
  if (f == hand_) {
    victim_frame_ = f;  // removed the page under the hand: it was the victim
  }
}

bool ClockPolicy::ReferenceBit(PageId page) const {
  auto it = frame_of_.find(page);
  return it != frame_of_.end() && frames_[it->second].ref;
}

}  // namespace pageforge
