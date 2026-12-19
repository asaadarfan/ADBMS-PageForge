#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "pageforge/buffer_pool.h"
#include "pageforge/extendible_hash.h"
#include "pageforge/index_runner.h"
#include "pageforge/ops_reader.h"
#include "pageforge/page_tracker.h"
#include "pageforge/policy_factory.h"

using pageforge::ExtendibleHash;
using pageforge::PageTracker;

namespace {

// Reads an expected/*.txt file, dropping comments and '\r'.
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

}  // namespace

TEST(ExtendibleHash, StartState) {
  PageTracker t;
  ExtendibleHash h(t);
  EXPECT_EQ(h.GlobalDepth(), 1);
  EXPECT_EQ(h.NumBuckets(), 2u);
  EXPECT_EQ(h.DirectorySize(), 2u);
  EXPECT_EQ(h.BucketPageFor(0), 1u);  // low bit 0
  EXPECT_EQ(h.BucketPageFor(1), 2u);  // low bit 1
  EXPECT_EQ(h.Accesses(), 0u);        // creating start pages is not counted
  EXPECT_EQ(h.StructureLine(), "hash,1,2,0,0,0,0");
}

TEST(ExtendibleHash, GetReadsDirectoryThenBucket) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  ExtendibleHash h(t);
  EXPECT_FALSE(h.Get(3));
  EXPECT_EQ(out.str(), "0 R\n2 R\n");
  EXPECT_EQ(h.GetsFound(), 0u);
}

TEST(ExtendibleHash, InsertWithRoomWritesBucket) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  ExtendibleHash h(t);
  h.Insert(6);
  EXPECT_EQ(out.str(), "0 R\n1 W\n");
  EXPECT_TRUE(h.Contains(6));
  EXPECT_TRUE(h.Get(6));
  EXPECT_EQ(h.GetsFound(), 1u);
}

TEST(ExtendibleHash, DuplicateInsertWritesBucketAndKeepsOneCopy) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  ExtendibleHash h(t);
  for (int k : {2, 4, 6, 8}) h.Insert(k);  // bucket on page 1 is full
  out.str("");
  h.Insert(4);  // exists: W bucket and stop, even though the bucket is full
  EXPECT_EQ(out.str(), "0 R\n1 W\n");
  EXPECT_EQ(h.Splits(), 0u);
  EXPECT_TRUE(h.Delete(4));
  EXPECT_FALSE(h.Contains(4));  // only one copy was stored
}

TEST(ExtendibleHash, SplitWithoutDoublingWhenLocalDepthIsLower) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  ExtendibleHash h(t);
  // Fill page 1 with keys ending in 00 and 10, forcing one doubling.
  for (int k : {0, 2, 4, 6}) h.Insert(k);
  h.Insert(8);  // split page 1 with doubling: 2 and 6 move to page 3
  EXPECT_EQ(h.GlobalDepth(), 2);
  EXPECT_EQ(h.Doublings(), 1u);
  EXPECT_EQ(h.BucketPageFor(2), 3u);
  EXPECT_EQ(h.BucketPageFor(6), 3u);
  EXPECT_EQ(h.BucketPageFor(8), 1u);

  // Page 2 (odd keys) still has local depth 1 < global depth 2: no doubling.
  for (int k : {1, 3, 5, 7}) h.Insert(k);
  out.str("");
  h.Insert(9);
  EXPECT_EQ(h.Doublings(), 1u);
  EXPECT_EQ(h.Splits(), 2u);
  EXPECT_EQ(h.GlobalDepth(), 2);
  EXPECT_EQ(h.LocalDepthFor(1), 2);
  EXPECT_EQ(h.LocalDepthFor(3), 2);
  EXPECT_EQ(h.BucketPageFor(3), 4u);  // bit 1 set: moved to the new page
  EXPECT_EQ(h.BucketPageFor(9), 2u);  // 9 = 1001, bit 1 clear
  // R dir, (full) W old, W new, W dir, retry: R dir, W bucket.
  EXPECT_EQ(out.str(), "0 R\n2 W\n4 W\n0 W\n0 R\n2 W\n");
}

TEST(ExtendibleHash, DeleteNeverMergesOrShrinks) {
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  ExtendibleHash h(t);
  for (int k : {4, 8, 12, 16, 20}) h.Insert(k);
  const auto depth = h.GlobalDepth();
  const auto buckets = h.NumBuckets();
  out.str("");
  EXPECT_TRUE(h.Delete(4));
  EXPECT_TRUE(h.Delete(12));
  EXPECT_TRUE(h.Delete(20));
  EXPECT_FALSE(h.Delete(20));  // not found: R bucket
  EXPECT_EQ(h.GlobalDepth(), depth);
  EXPECT_EQ(h.NumBuckets(), buckets);
  EXPECT_EQ(out.str(), "0 R\n4 W\n0 R\n4 W\n0 R\n4 W\n0 R\n4 R\n");
}

TEST(ExtendibleHash, NegativeKeysUseLowBits) {
  PageTracker t;
  ExtendibleHash h(t);
  h.Insert(-1);  // ...1111 in two's complement: low bit 1
  EXPECT_EQ(h.BucketPageFor(-1), 2u);
  EXPECT_TRUE(h.Get(-1));
}

TEST(ExtendibleHash, KeepsEveryKeyThroughManySplits) {
  PageTracker t;
  ExtendibleHash h(t);
  for (int k = 0; k < 500; ++k) h.Insert(k * 37 % 1009);
  for (int k = 0; k < 500; ++k) EXPECT_TRUE(h.Contains(k * 37 % 1009)) << k;
  EXPECT_EQ(h.NumBuckets(), 2u + h.Splits());
  EXPECT_EQ(h.DirectorySize(), std::size_t{1} << h.GlobalDepth());
}

// The brief's check for Part 3: --dump must match expected/ line by line,
// and the structure line must be hash,3,4,2,2,1,30.
TEST(ExtendibleHash, TinyFileMatchesExpectedDump) {
  auto ops = pageforge::ReadOpsFile(std::string(PAGEFORGE_TRACES_DIR) +
                                    "/idx_tiny_hash.ops");
  std::ostringstream out;
  PageTracker t(nullptr, &out);
  auto index = pageforge::MakeIndex("hash", t);
  ASSERT_TRUE(index != nullptr);
  pageforge::RunOps(ops, *index);

  EXPECT_EQ(SplitLines(out.str()),
            ExpectedLines("idx_tiny_hash_page_accesses.txt"));
  EXPECT_EQ(index->StructureLine(), "hash,3,4,2,2,1,30");
}

TEST(ExtendibleHash, TinyFileThroughBufferPool) {
  auto ops = pageforge::ReadOpsFile(std::string(PAGEFORGE_TRACES_DIR) +
                                    "/idx_tiny_hash.ops");
  pageforge::BufferPool pool(3, pageforge::MakePolicy("lru", 3));
  PageTracker t(&pool);
  auto index = pageforge::MakeIndex("hash", t);
  pageforge::RunOps(ops, *index);
  const auto& s = pool.Stats();
  EXPECT_EQ(s.hits + s.misses, 30u);  // every page touch is one pool access
  EXPECT_EQ(pool.ResultLine(), "lru,3,24,6,3,3,0.8000");
}

TEST(ExtendibleHash, RangeScanFileIsRejected) {
  std::vector<pageforge::IndexOp> ops(1);
  ops[0].type = pageforge::OpType::kRangeScan;
  PageTracker t;
  ExtendibleHash h(t);
  EXPECT_FALSE(h.SupportsRangeScan());
  EXPECT_THROW(pageforge::RunOps(ops, h), std::runtime_error);
  EXPECT_EQ(h.Accesses(), 0u);
}

TEST(PageTracker, CountsDumpsAndFeedsThePool) {
  std::ostringstream out;
  pageforge::BufferPool pool(2, pageforge::MakePolicy("lru", 2));
  PageTracker t(&pool, &out);
  t.Read(5);
  t.Write(5);
  t.Read(7);
  EXPECT_EQ(t.Accesses(), 3u);
  EXPECT_EQ(out.str(), "5 R\n5 W\n7 R\n");
  EXPECT_EQ(pool.Stats().hits, 1u);
  EXPECT_EQ(pool.Stats().misses, 2u);
  EXPECT_TRUE(pool.IsDirty(5));
}
