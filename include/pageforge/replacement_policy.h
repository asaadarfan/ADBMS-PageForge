#pragma once

#include <cstddef>
#include <string>

#include "pageforge/types.h"

namespace pageforge {

// Common interface of every page-replacement policy (brief, Table 1).
//
// The buffer pool owns the set of resident pages and the dirty flags. A policy
// only decides the order in which resident pages are given up. The pool drives
// it like this, for every access to page p:
//
//   hit:   RecordAccess(p)
//   miss:  OnMiss(p)
//          if the pool is full: v = Evict(); Remove(v);
//          RecordAccess(p)          // p is now loaded
//
// So the pool's main loop never changes when a different policy is plugged in.
class ReplacementPolicy {
 public:
  virtual ~ReplacementPolicy() = default;

  // Called on every access to a resident page, and once when a page is loaded.
  // A page the policy does not track yet is being loaded.
  virtual void RecordAccess(PageId page) = 0;

  // The pool is full: return the page to remove. Only called when Size() > 0.
  // May update internal state (e.g. Clock clears reference bits), but the
  // victim stays tracked until Remove() is called for it.
  virtual PageId Evict() = 0;

  // Forget a page that was evicted. After this, Size() is one smaller.
  virtual void Remove(PageId page) = 0;

  // Number of pages the policy tracks as resident.
  virtual std::size_t Size() const = 0;

  // Optional hook, called on every miss before any eviction, with the page
  // that is about to be loaded. Most policies ignore it; adaptive policies
  // such as ARC need to know the incoming page before they choose a victim.
  virtual void OnMiss(PageId /*page*/) {}

  // Short lowercase name used on the output line, e.g. "lru".
  virtual std::string Name() const = 0;
};

}  // namespace pageforge
