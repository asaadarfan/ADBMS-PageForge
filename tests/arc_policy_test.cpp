#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "pageforge/arc_policy.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/trace_reader.h"

using pageforge::AccessType;
using pageforge::ArcPolicy;
using pageforge::BufferPool;
using pageforge::PageId;

namespace {

using Pages = std::vector<PageId>;

// Owns a pool driven by ARC and keeps a pointer to the policy so the tests
// can look at its lists.
struct ArcPool {
  explicit ArcPool(std::size_t frames) {
    auto p = std::make_unique<ArcPolicy>(frames);
    arc = p.get();
    pool = std::make_unique<BufferPool>(frames, std::move(p));
  }
  void Read(std::initializer_list<PageId> pages) {
    for (PageId page : pages) pool->Access(page, AccessType::kRead);
  }
  ArcPolicy* arc = nullptr;
  std::unique_ptr<BufferPool> pool;
};

}  // namespace

TEST(ArcPolicy, NewPagesEnterT1) {
  ArcPool a(3);
  a.Read({1, 2, 3});
  EXPECT_EQ(a.arc->T1(), (Pages{1, 2, 3}));
  EXPECT_TRUE(a.arc->T2().empty());
  EXPECT_EQ(a.arc->P(), 0.0);
}

TEST(ArcPolicy, HitInT1MovesToMruOfT2) {
  ArcPool a(3);
  a.Read({1, 2, 3, 1});
  EXPECT_EQ(a.arc->T1(), (Pages{2, 3}));
  EXPECT_EQ(a.arc->T2(), (Pages{1}));
  a.Read({2});
  EXPECT_EQ(a.arc->T2(), (Pages{1, 2}));  // LRU first: 2 is now the MRU
}

TEST(ArcPolicy, EvictedPagesBecomeGhosts) {
  ArcPool a(3);
  a.Read({1, 2, 3, 1, 4});  // |T1| = 2 > p = 0: LRU of T1 (2) -> B1
  EXPECT_EQ(a.arc->B1(), (Pages{2}));
  EXPECT_EQ(a.arc->T1(), (Pages{3, 4}));
  EXPECT_EQ(a.arc->Size(), 3u);
  EXPECT_EQ(a.pool->Stats().evictions, 1u);
}

TEST(ArcPolicy, B1GhostHitGrowsPAndLoadsIntoT2) {
  ArcPool a(3);
  a.Read({1, 2, 3, 1, 4});
  a.Read({2});  // ghost hit in B1: p += max(|B2|/|B1|, 1) = 1
  EXPECT_DOUBLE_EQ(a.arc->P(), 1.0);
  EXPECT_EQ(a.arc->T2(), (Pages{1, 2}));
  EXPECT_EQ(a.arc->B1(), (Pages{3}));  // REPLACE: |T1| = 2 > 1
  EXPECT_EQ(a.pool->Stats().hits, 1u);  // a ghost hit is still a miss
}

TEST(ArcPolicy, B2GhostHitShrinksP) {
  ArcPool a(3);
  a.Read({1, 2, 3, 1, 4, 2, 5});  // 1 ends up in B2, p = 1
  EXPECT_EQ(a.arc->B2(), (Pages{1}));
  EXPECT_DOUBLE_EQ(a.arc->P(), 1.0);
  a.Read({1});  // ghost hit in B2: p -= max(|B1|/|B2|, 1) = 1
  EXPECT_DOUBLE_EQ(a.arc->P(), 0.0);
  EXPECT_EQ(a.arc->T2(), (Pages{2, 1}));
}

TEST(ArcPolicy, DropsT1LruWhenT1FullAndB1Empty) {
  // Case IV-A with |T1| = c: the LRU of T1 leaves without becoming a ghost,
  // and that still counts as an eviction.
  ArcPool a(2);
  a.Read({1, 2, 3});
  EXPECT_EQ(a.arc->T1(), (Pages{2, 3}));
  EXPECT_TRUE(a.arc->B1().empty());
  EXPECT_TRUE(a.arc->B2().empty());
  EXPECT_EQ(a.pool->Stats().evictions, 1u);
}

TEST(ArcPolicy, PIsCappedAtC) {
  ArcPool a(2);
  // Fill, push T1 pages out to B1, then keep hitting B1 ghosts.
  a.Read({1, 1, 2, 3, 2, 4, 3, 5, 4, 6, 5});
  EXPECT_LE(a.arc->P(), 2.0);
  EXPECT_GE(a.arc->P(), 0.0);
}

TEST(ArcPolicy, ZeroFramesRejected) {
  EXPECT_THROW(ArcPolicy(0), std::invalid_argument);
}

// The paper's invariants must hold after every access of the real traces:
//   |T1| + |T2| <= c, |T1| + |B1| <= c, |T1|+|T2|+|B1|+|B2| <= 2c, 0 <= p <= c
TEST(ArcPolicy, InvariantsHoldOnLargeTraces) {
  for (const char* name : {"zipf_reads.trace", "scan_pollution.trace",
                           "mixed.trace"}) {
    auto trace = pageforge::ReadTraceFile(std::string(PAGEFORGE_TRACES_DIR) +
                                          "/" + name);
    for (std::size_t c : {32u, 128u}) {
      ArcPool a(c);
      for (const auto& acc : trace) {
        a.pool->Access(acc);
        const std::size_t t1 = a.arc->T1().size();
        const std::size_t t2 = a.arc->T2().size();
        const std::size_t b1 = a.arc->B1().size();
        const std::size_t b2 = a.arc->B2().size();
        ASSERT_LE(t1 + t2, c) << name;
        ASSERT_LE(t1 + b1, c) << name;
        ASSERT_LE(t1 + t2 + b1 + b2, 2 * c) << name;
        ASSERT_TRUE(a.arc->P() >= 0.0 && a.arc->P() <= double(c)) << name;
        ASSERT_EQ(t1 + t2, a.pool->ResidentCount()) << name;
      }
    }
  }
}
