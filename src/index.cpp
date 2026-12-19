#include "pageforge/index.h"

#include <stdexcept>

namespace pageforge {

std::uint64_t Index::RangeScan(Key /*lo*/, Key /*hi*/) {
  throw std::logic_error("this index does not support range scans");
}

}  // namespace pageforge
