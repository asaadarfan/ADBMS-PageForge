#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "pageforge/replacement_policy.h"
#include "pageforge/types.h"

namespace pageforge {

struct BufferPoolStats {
  std::uint64_t hits = 0;
  std::uint64_t misses = 0;
  std::uint64_t evictions = 0;
  std::uint64_t writebacks = 0;

  // hits / (hits + misses), or 0 when there were no accesses.
  double HitRatio() const;
};

// Simulates a buffer pool of a fixed number of frames. It tracks only which
// page IDs are resident and whether each one is dirty; the replacement policy
// chooses victims. Rules (brief, Section 3):
//  - hit if the page is resident, otherwise a miss and the page is loaded;
//  - a miss with a full pool evicts one page (one eviction);
//  - W marks the page dirty, on a hit or on the load after a miss;
//  - evicting a dirty page counts one write-back;
//  - pages left at the end are not flushed and not counted.
class BufferPool {
 public:
  BufferPool(std::size_t frames, std::unique_ptr<ReplacementPolicy> policy);

  // Simulates one access. Returns true on a hit.
  bool Access(PageId page, AccessType type);
  bool Access(const PageAccess& a) { return Access(a.page, a.type); }

  const BufferPoolStats& Stats() const { return stats_; }
  std::size_t Frames() const { return frames_; }
  std::size_t ResidentCount() const { return dirty_.size(); }
  bool IsResident(PageId page) const { return dirty_.count(page) != 0; }
  bool IsDirty(PageId page) const;
  const ReplacementPolicy& Policy() const { return *policy_; }

  // The one-line result the instructor's script compares:
  // <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
  std::string ResultLine() const;

 private:
  std::size_t frames_;
  std::unique_ptr<ReplacementPolicy> policy_;
  std::unordered_map<PageId, bool> dirty_;  // resident page -> dirty flag
  BufferPoolStats stats_;
};

// Formats a result line from its parts (also used by the index simulator).
std::string FormatResultLine(const std::string& policy, std::size_t frames,
                             const BufferPoolStats& stats);

}  // namespace pageforge
