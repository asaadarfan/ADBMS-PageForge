#pragma once

#include <cstddef>
#include <list>
#include <optional>
#include <unordered_map>
#include <vector>

#include "pageforge/replacement_policy.h"

namespace pageforge {

// ARC (Adaptive Replacement Cache), Megiddo and Modha, FAST 2003.
//
//   T1: resident pages seen once recently      B1: ghosts evicted from T1
//   T2: resident pages seen at least twice     B2: ghosts evicted from T2
//
// c = number of frames, p = target size of T1 (a decimal number, starts at 0).
// For a request x the paper has four cases:
//   I   x in T1 or T2 (hit): move x to the MRU end of T2.
//   II  x in B1: p = min(p + max(|B2|/|B1|, 1), c); REPLACE; x -> MRU of T2.
//   III x in B2: p = max(p - max(|B1|/|B2|, 1), 0); REPLACE; x -> MRU of T2.
//   IV  x nowhere:
//       A |T1|+|B1| = c: if |T1| < c, drop LRU of B1 and REPLACE;
//                        else drop LRU of T1 from the cache (an eviction).
//       B |T1|+|B1| < c and total >= c: if total = 2c drop LRU of B2; REPLACE.
//       then x -> MRU of T1.
//   REPLACE: if |T1| >= 1 and (|T1| > p or (x in B2 and |T1| = p)) move LRU of
//            T1 to MRU of B1, else move LRU of T2 to MRU of B2.
//
// How this maps onto the pool's calls on a miss:
//   OnMiss(x)       classifies x (case II, III or IV), adapts p and trims the
//                   ghost lists, exactly where the paper does it.
//   Evict()         (pool full) runs the choice of REPLACE, or picks the LRU
//                   of T1 to drop in case IV-A, and returns that page.
//   Remove(v)       moves v to its ghost list (or drops it).
//   RecordAccess(x) puts x at the MRU end of T2 (ghost hit) or T1 (new page).
class ArcPolicy : public ReplacementPolicy {
 public:
  explicit ArcPolicy(std::size_t frames);

  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return t1_.Size() + t2_.Size(); }
  void OnMiss(PageId page) override;
  std::string Name() const override { return "arc"; }

  // For tests and for drawing the lists. Pages are listed LRU first.
  double P() const { return p_; }
  std::vector<PageId> T1() const { return t1_.Pages(); }
  std::vector<PageId> T2() const { return t2_.Pages(); }
  std::vector<PageId> B1() const { return b1_.Pages(); }
  std::vector<PageId> B2() const { return b2_.Pages(); }

 private:
  // A list with O(1) push to the MRU end, removal by page, and LRU lookup.
  class PageList {
   public:
    bool Contains(PageId page) const { return pos_.count(page) != 0; }
    std::size_t Size() const { return pos_.size(); }
    bool Empty() const { return pos_.empty(); }
    void PushMru(PageId page);
    bool Erase(PageId page);
    PageId Lru() const { return order_.back(); }
    PageId PopLru();
    std::vector<PageId> Pages() const;  // LRU first

   private:
    std::list<PageId> order_;  // front = MRU, back = LRU
    std::unordered_map<PageId, std::list<PageId>::iterator> pos_;
  };

  enum class MissKind { kNone, kInB1, kInB2, kNew };
  enum class Destination { kB1, kB2, kDrop };

  std::size_t c_;
  double p_ = 0.0;
  PageList t1_, t2_, b1_, b2_;

  // State carried from OnMiss to Evict / Remove / RecordAccess for one miss.
  MissKind miss_kind_ = MissKind::kNone;
  bool drop_t1_lru_ = false;  // case IV-A with |T1| = c (B1 empty)
  std::optional<PageId> victim_;
  Destination victim_dest_ = Destination::kDrop;
};

}  // namespace pageforge
