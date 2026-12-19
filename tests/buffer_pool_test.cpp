#include <memory>
#include <string>

#include <gtest/gtest.h>

#include "pageforge/buffer_pool.h"
#include "pageforge/lru_policy.h"
#include "pageforge/policy_factory.h"
#include "pageforge/trace_reader.h"

using pageforge::AccessType;
using pageforge::BufferPool;
using pageforge::BufferPoolStats;
using pageforge::LruPolicy;

namespace {

std::string RunTrace(const std::string& trace_name, std::size_t frames,
                     const std::string& policy) {
  auto trace = pageforge::ReadTraceFile(std::string(PAGEFORGE_TRACES_DIR) +
                                        "/" + trace_name);
  auto p = pageforge::MakePolicy(policy, frames);
  EXPECT_NE(p, nullptr) << policy;
  BufferPool pool(frames, std::move(p));
  for (const auto& a : trace) pool.Access(a);
  return pool.ResultLine();
}

}  // namespace

TEST(BufferPool, HitsMissesAndEvictions) {
  BufferPool pool(2, std::make_unique<LruPolicy>());
  EXPECT_FALSE(pool.Access(1, AccessType::kRead));  // miss, load
  EXPECT_FALSE(pool.Access(2, AccessType::kRead));  // miss, load
  EXPECT_TRUE(pool.Access(1, AccessType::kRead));   // hit
  EXPECT_FALSE(pool.Access(3, AccessType::kRead));  // miss, evict 2
  EXPECT_FALSE(pool.IsResident(2));
  EXPECT_TRUE(pool.IsResident(1));
  EXPECT_TRUE(pool.IsResident(3));

  const BufferPoolStats& s = pool.Stats();
  EXPECT_EQ(s.hits, 1u);
  EXPECT_EQ(s.misses, 3u);
  EXPECT_EQ(s.evictions, 1u);
  EXPECT_EQ(s.writebacks, 0u);
  EXPECT_EQ(pool.ResidentCount(), 2u);
  EXPECT_EQ(pool.Policy().Size(), 2u);
}

TEST(BufferPool, WriteOnLoadAndOnHitMarksDirty) {
  BufferPool pool(2, std::make_unique<LruPolicy>());
  pool.Access(1, AccessType::kWrite);  // dirty on load
  pool.Access(2, AccessType::kRead);
  pool.Access(2, AccessType::kWrite);  // dirty on hit
  EXPECT_TRUE(pool.IsDirty(1));
  EXPECT_TRUE(pool.IsDirty(2));

  pool.Access(3, AccessType::kRead);  // evicts 1: write-back
  pool.Access(4, AccessType::kRead);  // evicts 2: write-back
  pool.Access(1, AccessType::kRead);  // 1 comes back clean, evicts 3 (clean)
  EXPECT_FALSE(pool.IsDirty(1));
  EXPECT_EQ(pool.Stats().writebacks, 2u);
  EXPECT_EQ(pool.Stats().evictions, 3u);
}

TEST(BufferPool, PagesLeftAtEndAreNotFlushed) {
  BufferPool pool(4, std::make_unique<LruPolicy>());
  for (pageforge::PageId p = 1; p <= 4; ++p) pool.Access(p, AccessType::kWrite);
  EXPECT_EQ(pool.Stats().writebacks, 0u);
  EXPECT_EQ(pool.Stats().evictions, 0u);
}

TEST(BufferPool, ResultLineFormat) {
  BufferPoolStats s;
  s.hits = 1;
  s.misses = 2;
  s.evictions = 0;
  s.writebacks = 0;
  EXPECT_EQ(pageforge::FormatResultLine("lru", 3, s), "lru,3,1,2,0,0,0.3333");
  EXPECT_EQ(pageforge::FormatResultLine("lru", 3, BufferPoolStats{}),
            "lru,3,0,0,0,0,0.0000");
}

TEST(BufferPool, RejectsBadConstruction) {
  EXPECT_THROW(BufferPool(0, std::make_unique<LruPolicy>()),
               std::invalid_argument);
  EXPECT_THROW(BufferPool(3, nullptr), std::invalid_argument);
}

TEST(PolicyFactory, UnknownNameGivesNull) {
  EXPECT_EQ(pageforge::MakePolicy("fifo", 3), nullptr);
}

// Table 5 of the brief: tiny.trace with 3 frames.
TEST(TinyTrace, Lru) {
  EXPECT_EQ(RunTrace("tiny.trace", 3, "lru"), "lru,3,4,20,17,4,0.1667");
}

TEST(TinyTrace, Clock) {
  EXPECT_EQ(RunTrace("tiny.trace", 3, "clock"), "clock,3,3,21,18,4,0.1250");
}

TEST(TinyTrace, Lru2) {
  EXPECT_EQ(RunTrace("tiny.trace", 3, "lru2"), "lru2,3,9,15,12,3,0.3750");
}

TEST(TinyTrace, Arc) {
  EXPECT_EQ(RunTrace("tiny.trace", 3, "arc"), "arc,3,6,18,15,4,0.2500");
}

TEST(PolicyFactory, BuildsEveryListedPolicy) {
  for (const auto& name : pageforge::AvailablePolicies()) {
    auto p = pageforge::MakePolicy(name, 4);
    ASSERT_TRUE(p != nullptr) << name;
    EXPECT_EQ(p->Name(), name);
    EXPECT_EQ(p->Size(), 0u);
  }
  EXPECT_EQ(pageforge::AvailablePolicies().size(), 4u);
}

// The pool must stay consistent with the policy on a big trace.
TEST(BufferPool, CountsAddUpOnLargeTrace) {
  for (const auto& name : pageforge::AvailablePolicies()) {
    const char* policy = name.c_str();
    auto trace = pageforge::ReadTraceFile(std::string(PAGEFORGE_TRACES_DIR) +
                                          "/mixed.trace");
    BufferPool pool(32, pageforge::MakePolicy(policy, 32));
    for (const auto& a : trace) pool.Access(a);
    const auto& s = pool.Stats();
    EXPECT_EQ(s.hits + s.misses, trace.size()) << policy;
    EXPECT_EQ(s.misses - s.evictions, pool.ResidentCount()) << policy;
    EXPECT_EQ(pool.ResidentCount(), 32u) << policy;
    EXPECT_EQ(pool.Policy().Size(), 32u) << policy;
  }
}
