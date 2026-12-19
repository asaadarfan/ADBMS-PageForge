#include <gtest/gtest.h>

#include "pageforge/lru_policy.h"

using pageforge::LruPolicy;

TEST(LruPolicy, EvictsLeastRecentlyLoaded) {
  LruPolicy lru;
  lru.RecordAccess(1);
  lru.RecordAccess(2);
  lru.RecordAccess(3);
  EXPECT_EQ(lru.Size(), 3u);
  EXPECT_EQ(lru.Evict(), 1u);
}

TEST(LruPolicy, HitMakesPageMostRecent) {
  LruPolicy lru;
  lru.RecordAccess(1);
  lru.RecordAccess(2);
  lru.RecordAccess(3);
  lru.RecordAccess(1);  // hit: 1 becomes most recent
  EXPECT_EQ(lru.Evict(), 2u);
}

TEST(LruPolicy, EvictDoesNotForgetUntilRemove) {
  LruPolicy lru;
  lru.RecordAccess(1);
  lru.RecordAccess(2);
  EXPECT_EQ(lru.Evict(), 1u);
  EXPECT_EQ(lru.Size(), 2u);
  lru.Remove(1);
  EXPECT_EQ(lru.Size(), 1u);
  EXPECT_EQ(lru.Evict(), 2u);
}

TEST(LruPolicy, RemoveUnknownPageIsHarmless) {
  LruPolicy lru;
  lru.RecordAccess(5);
  lru.Remove(99);
  EXPECT_EQ(lru.Size(), 1u);
}

TEST(LruPolicy, EvictOnEmptyThrows) {
  LruPolicy lru;
  EXPECT_THROW(lru.Evict(), std::logic_error);
}
