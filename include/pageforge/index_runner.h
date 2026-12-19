#pragma once

#include <memory>
#include <string>
#include <vector>

#include "pageforge/index.h"
#include "pageforge/ops_reader.h"
#include "pageforge/page_tracker.h"

namespace pageforge {

// Builds an index by its command-line name (hash | btree). Returns nullptr if
// the name is unknown or not implemented yet.
std::unique_ptr<Index> MakeIndex(const std::string& name, PageTracker& tracker);

// Runs every operation on the index, in order. Throws std::runtime_error if
// the file contains a range scan and the index cannot do one.
void RunOps(const std::vector<IndexOp>& ops, Index& index);

}  // namespace pageforge
