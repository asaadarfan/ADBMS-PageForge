#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "pageforge/replacement_policy.h"

namespace pageforge {

// Builds a policy from its command-line name (lru | clock | lru2 | arc).
// Returns nullptr if the name is unknown or not implemented yet.
std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name,
                                              std::size_t frames);

// Names MakePolicy accepts, in the order the brief lists them.
std::vector<std::string> AvailablePolicies();

}  // namespace pageforge
