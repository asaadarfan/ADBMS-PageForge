#pragma once

#include <istream>
#include <string>
#include <vector>

#include "pageforge/index.h"

namespace pageforge {

enum class OpType { kInsert, kGet, kDelete, kRangeScan };

// One line of an operations file:
//   I <key>   insert         G <key>   get
//   D <key>   delete         S <lo> <hi>   range scan (B+tree only)
struct IndexOp {
  OpType type = OpType::kGet;
  Key key = 0;  // the key, or lo for a range scan
  Key hi = 0;   // only for a range scan
};

// Returns false for blank lines and '#' comments; throws std::runtime_error
// for a malformed line.
bool ParseOpLine(const std::string& line, IndexOp* out);

std::vector<IndexOp> ReadOps(std::istream& in);
std::vector<IndexOp> ReadOpsFile(const std::string& path);

}  // namespace pageforge
