#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "pageforge/bplus_tree.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/index_runner.h"
#include "pageforge/ops_reader.h"
#include "pageforge/page_tracker.h"
#include "pageforge/policy_factory.h"

using pageforge::BPlusTree;
using pageforge::Key;
using pageforge::PageId;
using pageforge::PageTracker;

namespace {

std::vector<std::string> ExpectedLines(const std::string& name) {
  std::ifstream in(std::string(PAGEFORGE_EXPECTED_DIR) + "/" + name);
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    lines.push_back(line);
  }
  return lines;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) lines.push_back(line);
  return lines;
}

using Keys = std::vector<Key>;

}  // namespace

TEST(BPlusTree, StartsAsEmptyRootLeafOnPage1) {
  PageTracker t;
  BPlusTree b(t);
  EXPECT_EQ(b.Root(), 1u);
  EXPECT_TRUE(b.IsLeaf(1));
  EXPECT_EQ(b.Height(), 1);
  EXPECT_EQ(b.NumNodes(), 1u);
  EXPECT_EQ(b.Accesses(), 0u);
  EXPECT_EQ(b.StructureLine(), "btree,1,1,0,0,0,0,0");
}

TEST(BPlusTree, RootLeafSplitMakesNewLeafThenNewRoot) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  BPlusTree b(t);
  for (Key k : {1, 2, 3, 4}) b.Insert(k);
  out.str("");
  b.Insert(5);
  // W leaf, W new leaf (page 2), W new root (page 3).
  EXPECT_EQ(out.str(), "1 W\n2 W\n3 W\n");
  EXPECT_EQ(b.Root(), 3u);
  EXPECT_EQ(b.Height(), 2);
  EXPECT_EQ(b.KeysOf(1), (Keys{1, 2, 3}));  // left keeps the first 3
  EXPECT_EQ(b.KeysOf(2), (Keys{4, 5}));     // right takes the last 2
  EXPECT_EQ(b.KeysOf(3), (Keys{4}));        // first key of right copied up
  EXPECT_EQ(b.LeafChain(), (std::vector<PageId>{1, 2}));
  EXPECT_EQ(b.LeafSplits(), 1u);
  EXPECT_EQ(b.InternalSplits(), 0u);
}

TEST(BPlusTree, ChildIsChosenByCountingKeysLessOrEqual) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  BPlusTree b(t);
  for (Key k : {1, 2, 3, 4, 5}) b.Insert(k);  // root [4], leaves [1 2 3] [4 5]
  out.str("");
  EXPECT_TRUE(b.Get(4));  // 4 <= 4 counts, so go right
  EXPECT_EQ(out.str(), "3 R\n2 R\n");
  out.str("");
  EXPECT_TRUE(b.Get(3));
  EXPECT_EQ(out.str(), "3 R\n1 R\n");
}

TEST(BPlusTree, ExistingKeyWritesLeafAndStops) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  BPlusTree b(t);
  for (Key k : {1, 2, 3, 4}) b.Insert(k);
  out.str("");
  b.Insert(3);  // leaf is full, but the key exists: no split
  EXPECT_EQ(out.str(), "1 W\n");
  EXPECT_EQ(b.LeafSplits(), 0u);
  EXPECT_EQ(b.KeysOf(1), (Keys{1, 2, 3, 4}));
}

TEST(BPlusTree, InternalSplitKeepsTwoMovesMiddleUp) {
  PageTracker t;
  BPlusTree b(t);
  for (Key k = 1; k <= 17; ++k) b.Insert(k);
  // Root 9 holds the middle key; page 3 keeps [4 7], page 8 takes [13 16].
  EXPECT_EQ(b.Root(), 9u);
  EXPECT_EQ(b.KeysOf(9), (Keys{10}));
  EXPECT_EQ(b.KeysOf(3), (Keys{4, 7}));
  EXPECT_EQ(b.KeysOf(8), (Keys{13, 16}));
  EXPECT_EQ(b.Height(), 3);
  EXPECT_EQ(b.InternalSplits(), 1u);
  EXPECT_EQ(b.Validate(), "");
}

TEST(BPlusTree, DeleteIsLazy) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  BPlusTree b(t);
  for (Key k : {1, 2, 3, 4, 5}) b.Insert(k);
  out.str("");
  EXPECT_TRUE(b.Delete(4));
  EXPECT_TRUE(b.Delete(5));   // right leaf is now empty, but stays
  EXPECT_FALSE(b.Delete(5));  // not found: R leaf
  EXPECT_EQ(out.str(), "3 R\n2 W\n3 R\n2 W\n3 R\n2 R\n");
  EXPECT_EQ(b.NumNodes(), 3u);
  EXPECT_EQ(b.KeysOf(3), (Keys{4}));  // separator is not changed
  EXPECT_EQ(b.Validate(), "");
}

TEST(BPlusTree, RangeScanFollowsLeafChainAndStopsAboveHi) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  BPlusTree b(t);
  for (Key k = 1; k <= 17; ++k) b.Insert(k);
  out.str("");
  EXPECT_EQ(b.RangeScan(5, 12), 8u);
  EXPECT_EQ(out.str(), "9 R\n3 R\n2 R\n4 R\n5 R\n6 R\n");
  out.str("");
  EXPECT_EQ(b.RangeScan(16, 100), 2u);  // runs off the last leaf
  EXPECT_EQ(out.str(), "9 R\n8 R\n7 R\n");
  out.str("");
  EXPECT_EQ(b.RangeScan(8, 8), 1u);  // 9 > hi stops inside the first leaf
  EXPECT_EQ(out.str(), "9 R\n3 R\n4 R\n");
  EXPECT_EQ(b.RangeKeys(), 11u);
}

TEST(BPlusTree, RangeScanCrossesEmptyLeaves) {
  PageTracker t;
  BPlusTree b(t);
  for (Key k = 1; k <= 11; ++k) b.Insert(k);  // leaves [1-3] [4-6] [7-9] [10 11]
  for (Key k : {4, 5, 6}) b.Delete(k);        // middle leaf emptied
  EXPECT_EQ(b.RangeScan(2, 10), 6u);          // 2 3, (empty), 7 8 9, 10
}

TEST(BPlusTree, RandomInsertsStayValidAndFindable) {
  PageTracker t;
  BPlusTree b(t);
  std::set<Key> inserted;
  for (int i = 0; i < 3000; ++i) {
    const Key k = (static_cast<Key>(i) * 7919) % 10007;
    b.Insert(k);
    inserted.insert(k);
  }
  ASSERT_EQ(b.Validate(), "");
  for (Key k : inserted) ASSERT_TRUE(b.Get(k)) << k;
  EXPECT_FALSE(b.Get(-5));
  EXPECT_EQ(b.RangeScan(0, 10006), inserted.size());
  EXPECT_EQ(b.NumNodes(),
            1 + b.LeafSplits() + b.InternalSplits() + (b.Height() - 1));
}

// The brief's check for Part 4: --dump must match expected/ line by line,
// and the structure line must be btree,3,9,5,1,1,8,56.
TEST(BPlusTree, TinyFileMatchesExpectedDump) {
  auto ops = pageforge::ReadOpsFile(std::string(PAGEFORGE_TRACES_DIR) +
                                    "/idx_tiny_btree.ops");
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  auto index = pageforge::MakeIndex("btree", t);
  ASSERT_TRUE(index != nullptr);
  pageforge::RunOps(ops, *index);

  EXPECT_EQ(SplitLines(out.str()),
            ExpectedLines("idx_tiny_btree_page_accesses.txt"));
  EXPECT_EQ(index->StructureLine(), "btree,3,9,5,1,1,8,56");
}

TEST(BPlusTree, LargeFilesRunThroughEveryPolicy) {
  for (const char* file : {"idx_point.ops", "idx_range.ops"}) {
    auto ops = pageforge::ReadOpsFile(std::string(PAGEFORGE_TRACES_DIR) + "/" +
                                      file);
    for (const auto& policy : pageforge::AvailablePolicies()) {
      pageforge::BufferPool pool(32, pageforge::MakePolicy(policy, 32));
      PageTracker t(&pool);
      BPlusTree b(t);
      pageforge::RunOps(ops, b);
      EXPECT_EQ(b.Validate(), "") << file;
      EXPECT_EQ(pool.Stats().hits + pool.Stats().misses, b.Accesses()) << file;
    }
  }
}
