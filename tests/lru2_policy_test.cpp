#include <gtest/gtest.h>

#include "pageforge/lru2_policy.h"

using pageforge::Lru2Policy;

TEST(Lru2Policy, OneAccessPagesGoFirstEarliestFirst) {
  Lru2Policy p;
  p.RecordAccess(1);  // t=0
  p.RecordAccess(2);  // t=1
  p.RecordAccess(3);  // t=2
  EXPECT_EQ(p.Evict(), 1u);
}

TEST(Lru2Policy, PageWithOneAccessBeatsOlderPageWithTwo) {
  Lru2Policy p;
  p.RecordAccess(1);  // t=0
  p.RecordAccess(1);  // t=1: page 1 now has 2 accesses
  p.RecordAccess(2);  // t=2: page 2 has only 1 access, but is more recent
  EXPECT_EQ(p.Evict(), 2u);
}

TEST(Lru2Policy, OldestSecondMostRecentAccessIsEvicted) {
  // Here LRU would evict 2 (least recent), but LRU-2 evicts 1: page 1's
  // second most recent access (t=1) is older than page 2's (t=2).
  Lru2Policy p;
  p.RecordAccess(1);  // t=0
  p.RecordAccess(1);  // t=1
  p.RecordAccess(2);  // t=2
  p.RecordAccess(2);  // t=3
  p.RecordAccess(1);  // t=4: page 1 times {4, 1}, page 2 times {3, 2}
  EXPECT_EQ(p.Evict(), 1u);
}

TEST(Lru2Policy, KeepsOnlyLastTwoAccesses) {
  Lru2Policy p;
  p.RecordAccess(1);  // t=0
  p.RecordAccess(2);  // t=1
  p.RecordAccess(2);  // t=2: page 2 times {2, 1}
  p.RecordAccess(1);  // t=3: page 1 times {3, 0}
  p.RecordAccess(1);  // t=4: page 1 times {4, 3}, t=0 is forgotten
  EXPECT_EQ(p.Evict(), 2u);
}

TEST(Lru2Policy, HistoryIsDeletedOnEviction) {
  Lru2Policy p;
  p.RecordAccess(1);
  p.RecordAccess(1);
  p.RecordAccess(2);
  p.RecordAccess(2);
  p.Remove(1);
  EXPECT_EQ(p.Size(), 1u);
  p.RecordAccess(1);  // back with a fresh, single-access history
  EXPECT_EQ(p.Evict(), 1u);
}

TEST(Lru2Policy, TimeAdvancesOnEveryAccess) {
  Lru2Policy p;
  p.RecordAccess(1);
  p.RecordAccess(1);
  p.RecordAccess(2);
  EXPECT_EQ(p.Now(), 3u);
}

TEST(Lru2Policy, EvictOnEmptyThrows) {
  Lru2Policy p;
  EXPECT_THROW(p.Evict(), std::logic_error);
}
