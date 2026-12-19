// Analysis tool for the report (not one of the graded programs).
//
// ./level_misses <ops_file> <hash|btree> <frames> <policy>
//
// For an operations file made of inserts followed only by gets (idx_point),
// prints how many buffer pool misses the lookup phase had at each step of a
// lookup: for the B+tree, level 1 (root) down to the leaf; for the hash, the
// directory then the bucket. Output, one CSV line:
//   <index>,<frames>,<policy>,<gets>,<misses at step 1>,<misses at step 2>,...
//
// It shows which pages stay hot, e.g. that the upper levels of the B+tree
// are almost never missed.

#include <cctype>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "pageforge/buffer_pool.h"
#include "pageforge/index_runner.h"
#include "pageforge/ops_reader.h"
#include "pageforge/page_tracker.h"
#include "pageforge/policy_factory.h"

int main(int argc, char** argv) {
  using namespace pageforge;
  if (argc != 5) {
    std::cerr << "usage: " << argv[0]
              << " <ops_file> <hash|btree> <frames> <policy>\n";
    return 1;
  }
  try {
    const auto ops = ReadOpsFile(argv[1]);
    const std::string index_name = argv[2];
    const std::size_t frames = static_cast<std::size_t>(std::stoull(argv[3]));
    const std::string policy = argv[4];

    // Split into the insert phase and the lookup phase.
    std::size_t first_get = 0;
    while (first_get < ops.size() && ops[first_get].type == OpType::kInsert) {
      ++first_get;
    }
    const std::vector<IndexOp> inserts(ops.begin(), ops.begin() + first_get);
    const std::vector<IndexOp> gets(ops.begin() + first_get, ops.end());
    for (const auto& op : gets) {
      if (op.type != OpType::kGet) {
        throw std::runtime_error("expected only gets after the inserts");
      }
    }
    if (gets.empty()) throw std::runtime_error("no gets in the file");

    // Record the page-access sequence of both phases.
    std::ostringstream dump;
    PageTracker tracker(nullptr, &dump);
    auto index = MakeIndex(index_name, tracker);
    if (!index) throw std::runtime_error("unknown index " + index_name);
    RunOps(inserts, *index);
    const std::uint64_t insert_accesses = tracker.Accesses();
    RunOps(gets, *index);
    const std::uint64_t lookup_accesses = tracker.Accesses() - insert_accesses;
    if (lookup_accesses % gets.size() != 0) {
      throw std::runtime_error("gets do not all touch the same number of pages");
    }
    const std::size_t steps = lookup_accesses / gets.size();

    // Replay it through the buffer pool and count misses by step.
    auto p = MakePolicy(policy, frames);
    if (!p) throw std::runtime_error("unknown policy " + policy);
    BufferPool pool(frames, std::move(p));
    std::vector<std::uint64_t> misses(steps, 0);
    std::istringstream in(dump.str());
    PageId page;
    char rw;
    std::uint64_t i = 0;
    while (in >> page >> rw) {
      const bool hit =
          pool.Access(page, rw == 'W' ? AccessType::kWrite : AccessType::kRead);
      if (i >= insert_accesses && !hit) {
        ++misses[(i - insert_accesses) % steps];
      }
      ++i;
    }

    std::cout << index_name << ',' << frames << ',' << policy << ','
              << gets.size();
    for (auto m : misses) std::cout << ',' << m;
    std::cout << '\n';
  } catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
