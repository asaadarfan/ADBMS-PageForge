#include "pageforge/index_runner.h"

#include <stdexcept>

#include "pageforge/bplus_tree.h"
#include "pageforge/extendible_hash.h"

namespace pageforge {

std::unique_ptr<Index> MakeIndex(const std::string& name, PageTracker& tracker) {
  if (name == "hash") {
    return std::make_unique<ExtendibleHash>(tracker);
  }
  if (name == "btree") {
    return std::make_unique<BPlusTree>(tracker);
  }
  return nullptr;
}

void RunOps(const std::vector<IndexOp>& ops, Index& index) {
  // Check up front, so an unsupported file fails before any output.
  if (!index.SupportsRangeScan()) {
    for (const auto& op : ops) {
      if (op.type == OpType::kRangeScan) {
        throw std::runtime_error(
            "operations file has a range scan (S), which this index does not "
            "support");
      }
    }
  }

  for (const auto& op : ops) {
    switch (op.type) {
      case OpType::kInsert:
        index.Insert(op.key);
        break;
      case OpType::kGet:
        index.Get(op.key);
        break;
      case OpType::kDelete:
        index.Delete(op.key);
        break;
      case OpType::kRangeScan:
        index.RangeScan(op.key, op.hi);
        break;
    }
  }
}

}  // namespace pageforge
