#pragma once

#include <cstdint>

namespace pageforge {

// A page is identified only by its number: there is no real disk or data.
using PageId = std::uint64_t;

enum class AccessType { kRead, kWrite };

// One line of a trace: "<page_id> <R|W>".
struct PageAccess {
  PageId page = 0;
  AccessType type = AccessType::kRead;
};

}  // namespace pageforge
