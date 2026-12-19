#pragma once

#include <cstdint>
#include <string>

#include "pageforge/page_tracker.h"

namespace pageforge {

using Key = std::int64_t;

// Common interface of the two disk-style indexes (extendible hash, B+tree).
//
// Keys are kept in ordinary in-memory structures. What the simulation cares
// about is which pages each operation touches: every touch goes through the
// PageTracker, and from there to the buffer pool.
class Index {
 public:
  explicit Index(PageTracker& tracker) : tracker_(tracker) {}
  virtual ~Index() = default;
  Index(const Index&) = delete;
  Index& operator=(const Index&) = delete;

  virtual void Insert(Key key) = 0;
  // Returns true if the key was found (and counts it in gets_found).
  virtual bool Get(Key key) = 0;
  // Returns true if the key was found and removed.
  virtual bool Delete(Key key) = 0;

  virtual bool SupportsRangeScan() const { return false; }
  // Number of keys in [lo, hi]. Only called if SupportsRangeScan().
  virtual std::uint64_t RangeScan(Key lo, Key hi);

  // The first output line of index_sim, e.g. "hash,3,4,2,2,1,30".
  virtual std::string StructureLine() const = 0;

  std::uint64_t GetsFound() const { return gets_found_; }
  std::uint64_t Accesses() const { return tracker_.Accesses(); }

 protected:
  PageTracker& tracker_;
  std::uint64_t gets_found_ = 0;
};

}  // namespace pageforge
