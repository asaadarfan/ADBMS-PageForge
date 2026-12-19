#include <gtest/gtest.h>

#include "pageforge/clock_policy.h"

using pageforge::ClockPolicy;

TEST(ClockPolicy, LoadedPageGetsBitOne) {
  ClockPolicy clock(3);
  clock.RecordAccess(7);
  EXPECT_TRUE(clock.ReferenceBit(7));
  EXPECT_EQ(clock.Size(), 1u);
}

TEST(ClockPolicy, AllBitsSetFirstSweepClearsThenEvictsFrameZero) {
  ClockPolicy clock(3);
  clock.RecordAccess(1);  // frame 0
  clock.RecordAccess(2);  // frame 1
  clock.RecordAccess(3);  // frame 2
  EXPECT_EQ(clock.Hand(), 0u);
  // Every bit is 1: the hand clears all three and comes back to frame 0.
  EXPECT_EQ(clock.Evict(), 1u);
  EXPECT_FALSE(clock.ReferenceBit(2));
  EXPECT_FALSE(clock.ReferenceBit(3));
  EXPECT_EQ(clock.Hand(), 0u);
}

TEST(ClockPolicy, NewPageTakesVictimFrameAndHandMovesPastIt) {
  ClockPolicy clock(3);
  clock.RecordAccess(1);
  clock.RecordAccess(2);
  clock.RecordAccess(3);
  EXPECT_EQ(clock.Evict(), 1u);
  clock.Remove(1);
  clock.RecordAccess(4);  // goes to frame 0, hand moves to frame 1
  EXPECT_EQ(clock.Hand(), 1u);
  EXPECT_TRUE(clock.ReferenceBit(4));
  // Bits of 2 and 3 are 0, so 2 (frame 1) is next.
  EXPECT_EQ(clock.Evict(), 2u);
}

TEST(ClockPolicy, HitGivesSecondChance) {
  ClockPolicy clock(3);
  clock.RecordAccess(1);
  clock.RecordAccess(2);
  clock.RecordAccess(3);
  EXPECT_EQ(clock.Evict(), 1u);
  clock.Remove(1);
  clock.RecordAccess(4);  // frame 0, hand -> 1
  clock.RecordAccess(2);  // hit: bit of 2 back to 1
  // Hand at frame 1 (page 2, bit 1): clear, advance; frame 2 (page 3, bit 0).
  EXPECT_EQ(clock.Evict(), 3u);
  EXPECT_FALSE(clock.ReferenceBit(2));
}

TEST(ClockPolicy, ZeroFramesRejected) {
  EXPECT_THROW(ClockPolicy(0), std::invalid_argument);
}
