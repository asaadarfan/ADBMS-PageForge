#include "pageforge/policy_factory.h"

#include "pageforge/clock_policy.h"
#include "pageforge/lru_policy.h"

namespace pageforge {

std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name,
                                              std::size_t frames) {
  if (name == "lru") {
    return std::make_unique<LruPolicy>();
  }
  if (name == "clock") {
    return std::make_unique<ClockPolicy>(frames);
  }
  // Increment 2 adds "lru2" and "arc" here.
  return nullptr;
}

std::vector<std::string> AvailablePolicies() { return {"lru", "clock"}; }

}  // namespace pageforge
