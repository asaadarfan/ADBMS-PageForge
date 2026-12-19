#include "pageforge/extendible_hash.h"

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace pageforge {

namespace {

// hash(k) = k. Negative keys use their two's complement bits.
std::uint64_t HashBits(Key key) { return static_cast<std::uint64_t>(key); }

bool HasKey(const std::vector<Key>& keys, Key key) {
  return std::find(keys.begin(), keys.end(), key) != keys.end();
}

}  // namespace

ExtendibleHash::ExtendibleHash(PageTracker& tracker) : Index(tracker) {
  // Start state; creating these pages is not counted as accesses.
  buckets_.push_back(Bucket{1, 1, {}});  // directory entry 0 (low bit 0)
  buckets_.push_back(Bucket{2, 1, {}});  // directory entry 1 (low bit 1)
  directory_ = {0, 1};
}

std::size_t ExtendibleHash::DirIndex(Key key) const {
  const std::uint64_t mask = (std::uint64_t{1} << global_depth_) - 1;
  return static_cast<std::size_t>(HashBits(key) & mask);
}

void ExtendibleHash::Insert(Key key) {
  while (true) {
    tracker_.Read(kDirectoryPage);
    Bucket& b = BucketFor(key);
    if (HasKey(b.keys, key) || b.keys.size() < kBucketCapacity) {
      if (!HasKey(b.keys, key)) {
        b.keys.push_back(key);
      }
      tracker_.Write(b.page);
      return;
    }
    // Full: split, then retry from reading the directory.
    Split(directory_[DirIndex(key)]);
  }
}

void ExtendibleHash::Split(std::size_t bucket_id) {
  // Keys are distinct and hash(k) = k, so a 64-bit key space can never need
  // more than 64 levels; this guard only catches a broken invariant.
  if (buckets_[bucket_id].local_depth >= 63) {
    throw std::logic_error("extendible hash: bucket cannot be split further");
  }

  if (buckets_[bucket_id].local_depth == global_depth_) {
    // Double the directory: the new half is a copy of the old half.
    const std::size_t old_size = directory_.size();
    directory_.reserve(old_size * 2);
    for (std::size_t i = 0; i < old_size; ++i) {
      directory_.push_back(directory_[i]);
    }
    ++global_depth_;
    ++doublings_;
  }

  const int bit = buckets_[bucket_id].local_depth;  // bit number, from 0
  const std::uint64_t bit_mask = std::uint64_t{1} << bit;

  // buckets_ may reallocate here, so take references only afterwards.
  const std::size_t new_id = buckets_.size();
  buckets_.push_back(Bucket{next_page_++, bit + 1, {}});
  Bucket& old_b = buckets_[bucket_id];
  Bucket& new_b = buckets_[new_id];
  old_b.local_depth = bit + 1;

  // Move the keys whose bit `bit` is 1, keeping their order.
  std::vector<Key> stay;
  for (Key k : old_b.keys) {
    (HashBits(k) & bit_mask ? new_b.keys : stay).push_back(k);
  }
  old_b.keys = std::move(stay);

  // Re-point directory entries that had the old bucket and have the bit set.
  for (std::size_t i = 0; i < directory_.size(); ++i) {
    if (directory_[i] == bucket_id && (i & bit_mask) != 0) {
      directory_[i] = new_id;
    }
  }

  ++splits_;
  tracker_.Write(old_b.page);
  tracker_.Write(new_b.page);
  tracker_.Write(kDirectoryPage);
}

bool ExtendibleHash::Get(Key key) {
  tracker_.Read(kDirectoryPage);
  const Bucket& b = BucketFor(key);
  tracker_.Read(b.page);
  const bool found = HasKey(b.keys, key);
  if (found) ++gets_found_;
  return found;
}

bool ExtendibleHash::Delete(Key key) {
  tracker_.Read(kDirectoryPage);
  Bucket& b = BucketFor(key);
  auto it = std::find(b.keys.begin(), b.keys.end(), key);
  if (it == b.keys.end()) {
    tracker_.Read(b.page);
    return false;
  }
  b.keys.erase(it);
  tracker_.Write(b.page);
  return true;
}

std::string ExtendibleHash::StructureLine() const {
  std::ostringstream out;
  out << "hash," << global_depth_ << ',' << buckets_.size() << ',' << splits_
      << ',' << doublings_ << ',' << gets_found_ << ',' << Accesses();
  return out.str();
}

PageId ExtendibleHash::BucketPageFor(Key key) const { return BucketFor(key).page; }

int ExtendibleHash::LocalDepthFor(Key key) const {
  return BucketFor(key).local_depth;
}

bool ExtendibleHash::Contains(Key key) const {
  return HasKey(BucketFor(key).keys, key);
}

}  // namespace pageforge
