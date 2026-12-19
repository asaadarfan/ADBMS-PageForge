#pragma once

#include <cstdint>
#include <ostream>

#include "pageforge/buffer_pool.h"
#include "pageforge/types.h"

namespace pageforge {

// Turns an index's page touches into buffer pool accesses.
//
// Every bucket or tree node is one page. Each touch is one access, R or W,
// counted exactly like a trace line. The tracker:
//  - counts every access (the "accesses" field of the structure line),
//  - optionally prints it as "<page_id> <R|W>" (index_sim --dump),
//  - optionally feeds it to a buffer pool.
// Both the pool and the dump stream may be null, so an index can be tested on
// its own.
class PageTracker {
 public:
  explicit PageTracker(BufferPool* pool = nullptr, std::ostream* dump = nullptr)
      : pool_(pool), dump_(dump) {}

  void Read(PageId page) { Touch(page, AccessType::kRead); }
  void Write(PageId page) { Touch(page, AccessType::kWrite); }
  void Touch(PageId page, AccessType type);

  std::uint64_t Accesses() const { return accesses_; }

 private:
  BufferPool* pool_;
  std::ostream* dump_;
  std::uint64_t accesses_ = 0;
};

}  // namespace pageforge
