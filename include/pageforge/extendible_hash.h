#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "pageforge/index.h"

namespace pageforge {

// Extendible hash index whose directory and buckets live in pages.
//
// Rules (brief, Table 3 and "Hash split"):
//  - Each bucket holds 4 keys. hash(k) = k; the low global_depth bits pick the
//    directory entry.
//  - Start: directory on page 0, global depth 1, buckets on pages 1 and 2 with
//    local depth 1, next new page ID 3. Creating these is not counted.
//  - Get:    R directory, R bucket.
//  - Insert: R directory. Key already there -> W bucket, stop. Room -> W
//            bucket, stop. Full -> split, then retry from R directory.
//  - Delete: R directory. Found -> W bucket and remove; else R bucket.
//            Buckets never merge and the directory never shrinks.
//  - Split:  if local depth == global depth, double the directory first (the
//            new half copies the old half) and add 1 to the global depth. The
//            new bucket takes the next page ID. Keys whose bit number
//            local_depth is 1 move to it, and so do the directory entries
//            that pointed to the old bucket with that bit set. Both buckets
//            get local depth + 1. Accesses: W old, W new, W directory.
class ExtendibleHash : public Index {
 public:
  static constexpr std::size_t kBucketCapacity = 4;
  static constexpr PageId kDirectoryPage = 0;

  explicit ExtendibleHash(PageTracker& tracker);

  void Insert(Key key) override;
  bool Get(Key key) override;
  bool Delete(Key key) override;

  // hash,<global_depth>,<buckets>,<splits>,<doublings>,<gets_found>,<accesses>
  std::string StructureLine() const override;

  int GlobalDepth() const { return global_depth_; }
  std::size_t NumBuckets() const { return buckets_.size(); }
  std::size_t DirectorySize() const { return directory_.size(); }
  std::uint64_t Splits() const { return splits_; }
  std::uint64_t Doublings() const { return doublings_; }

  // For tests: where a key lives, without touching any page.
  PageId BucketPageFor(Key key) const;
  int LocalDepthFor(Key key) const;
  bool Contains(Key key) const;

 private:
  struct Bucket {
    PageId page = 0;
    int local_depth = 0;
    std::vector<Key> keys;
  };

  std::size_t DirIndex(Key key) const;
  Bucket& BucketFor(Key key) { return buckets_[directory_[DirIndex(key)]]; }
  const Bucket& BucketFor(Key key) const {
    return buckets_[directory_[DirIndex(key)]];
  }
  void Split(std::size_t bucket_id);

  int global_depth_ = 1;
  std::vector<std::size_t> directory_;  // directory entry -> index in buckets_
  std::vector<Bucket> buckets_;
  PageId next_page_ = 3;
  std::uint64_t splits_ = 0;
  std::uint64_t doublings_ = 0;
};

}  // namespace pageforge
