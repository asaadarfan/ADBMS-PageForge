#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include "pageforge/replacement_policy.h"

namespace pageforge {

// Clock (second chance), following the brief's rules exactly:
//  - N frames in a ring, each with a reference bit.
//  - A hit sets the bit to 1. A loaded page gets bit 1.
//  - The hand starts at frame 0. Free frames are filled in order 0, 1, 2, ...
//  - To evict, look at the frame under the hand: if its bit is 1, clear it and
//    advance; if it is 0, that page is the victim.
//  - The new page takes the victim's frame and the hand moves one step past it.
class ClockPolicy : public ReplacementPolicy {
 public:
  explicit ClockPolicy(std::size_t frames);

  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return frame_of_.size(); }
  std::string Name() const override { return "clock"; }

  // For tests and debugging.
  std::size_t Hand() const { return hand_; }
  bool ReferenceBit(PageId page) const;

 private:
  struct Frame {
    bool used = false;
    PageId page = 0;
    bool ref = false;
  };

  void Advance() { hand_ = (hand_ + 1) % frames_.size(); }

  std::vector<Frame> frames_;
  std::unordered_map<PageId, std::size_t> frame_of_;
  std::set<std::size_t> free_frames_;  // lowest index is filled first
  std::size_t hand_ = 0;
  // Frame freed by the last eviction; the next load goes there and the hand
  // then moves one step past it.
  std::optional<std::size_t> victim_frame_;
};

}  // namespace pageforge
