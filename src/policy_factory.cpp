#include "pageforge/policy_factory.h"

#include "pageforge/arc_policy.h"
#include "pageforge/clock_policy.h"
#include "pageforge/lru2_policy.h"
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
  if (name == "lru2") {
    return std::make_unique<Lru2Policy>();
  }
  if (name == "arc") {
    return std::make_unique<ArcPolicy>(frames);
  }
  return nullptr;
}

std::vector<std::string> AvailablePolicies() {
  return {"lru", "clock", "lru2", "arc"};
}

}  // namespace pageforge
