#include "pageforge/buffer_pool.h"

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace pageforge {

double BufferPoolStats::HitRatio() const {
  const std::uint64_t total = hits + misses;
  return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
}

BufferPool::BufferPool(std::size_t frames,
                       std::unique_ptr<ReplacementPolicy> policy)
    : frames_(frames), policy_(std::move(policy)) {
  if (frames_ == 0) {
    throw std::invalid_argument("buffer pool needs at least one frame");
  }
  if (!policy_) {
    throw std::invalid_argument("buffer pool needs a replacement policy");
  }
  dirty_.reserve(frames_ * 2);
}

bool BufferPool::Access(PageId page, AccessType type) {
  const bool is_write = (type == AccessType::kWrite);

  auto it = dirty_.find(page);
  if (it != dirty_.end()) {
    ++stats_.hits;
    if (is_write) {
      it->second = true;
    }
    policy_->RecordAccess(page);
    return true;
  }

  ++stats_.misses;
  policy_->OnMiss(page);

  if (dirty_.size() >= frames_) {
    const PageId victim = policy_->Evict();
    auto v = dirty_.find(victim);
    if (v == dirty_.end()) {
      throw std::logic_error("policy " + policy_->Name() +
                             " chose a victim that is not resident: " +
                             std::to_string(victim));
    }
    if (v->second) {
      ++stats_.writebacks;  // dirty page is written back, flag cleared
    }
    dirty_.erase(v);
    policy_->Remove(victim);
    ++stats_.evictions;
  }

  dirty_.emplace(page, is_write);
  policy_->RecordAccess(page);
  return false;
}

bool BufferPool::IsDirty(PageId page) const {
  auto it = dirty_.find(page);
  return it != dirty_.end() && it->second;
}

std::string BufferPool::ResultLine() const {
  return FormatResultLine(policy_->Name(), frames_, stats_);
}

std::string FormatResultLine(const std::string& policy, std::size_t frames,
                             const BufferPoolStats& stats) {
  std::ostringstream out;
  out << policy << ',' << frames << ',' << stats.hits << ',' << stats.misses
      << ',' << stats.evictions << ',' << stats.writebacks << ','
      << std::fixed << std::setprecision(4) << stats.HitRatio();
  return out.str();
}

}  // namespace pageforge
