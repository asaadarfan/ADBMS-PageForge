#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "pageforge/index.h"

namespace pageforge {

// B+tree index whose nodes live in pages.
//
// Rules (brief, Table 3 and the two split paragraphs):
//  - A node holds at most 4 keys. The child to follow is found by counting
//    the node's keys that are <= k.
//  - Start: the root is an empty leaf on page 1; the next new page ID is 2.
//  - Get:    R every node from the root down to the leaf.
//  - Insert: R each internal node on the path, W the leaf. If the key exists,
//            stop. If the leaf now has 5 keys, split it.
//  - Delete: R each internal node, then W the leaf if the key is found,
//            otherwise R it. No borrowing or merging (lazy delete).
//  - Range scan [lo, hi]: go to lo's leaf like a Get and count keys in range.
//            While every key in the leaf is <= hi and there is a next leaf,
//            R the next leaf and go on. Stop at the first key above hi.
//  - Leaf split: the left leaf keeps the first 3 keys, a new right leaf takes
//            the last 2 and the old next-leaf pointer; the right leaf's first
//            key is copied up as the separator. W new leaf.
//  - Internal step: W the parent and insert the separator after the pointer
//            to the left child. If the parent now has 5 keys, the left node
//            keeps the first 2 keys, the middle key moves up, and a new right
//            node takes the last 2 keys and their children. W new node and
//            repeat one level up. If the root splits, make a new root with one
//            key and W it. New pages are numbered in the order they are made.
class BPlusTree : public Index {
 public:
  static constexpr std::size_t kMaxKeys = 4;
  static constexpr PageId kNoPage = std::numeric_limits<PageId>::max();

  explicit BPlusTree(PageTracker& tracker);

  void Insert(Key key) override;
  bool Get(Key key) override;
  bool Delete(Key key) override;
  bool SupportsRangeScan() const override { return true; }
  std::uint64_t RangeScan(Key lo, Key hi) override;

  // btree,<height>,<nodes>,<leaf_splits>,<internal_splits>,<gets_found>,
  //       <range_keys>,<accesses>
  std::string StructureLine() const override;

  int Height() const { return height_; }
  std::size_t NumNodes() const { return nodes_.size() - 1; }  // page 0 unused
  std::uint64_t LeafSplits() const { return leaf_splits_; }
  std::uint64_t InternalSplits() const { return internal_splits_; }
  std::uint64_t RangeKeys() const { return range_keys_; }
  PageId Root() const { return root_; }

  // For tests: the keys of a page, and the leaf chain from the leftmost leaf.
  // Neither touches a page.
  const std::vector<Key>& KeysOf(PageId page) const { return nodes_[page].keys; }
  bool IsLeaf(PageId page) const { return nodes_[page].leaf; }
  std::vector<PageId> LeafChain() const;
  // Checks ordering, separators, fan-out and equal leaf depth. Returns an
  // empty string if the tree is valid, else a description of the problem.
  std::string Validate() const;

 private:
  struct Node {
    bool leaf = true;
    std::vector<Key> keys;
    std::vector<PageId> children;  // internal nodes: keys.size() + 1 entries
    PageId next = kNoPage;         // leaves: the next leaf to the right
  };

  // Number of keys in `node` that are <= key: the child index to follow.
  static std::size_t ChildIndex(const Node& node, Key key);

  // Walks from the root to the leaf for `key`, reading every internal node
  // on the way. Returns the leaf; `path` gets the internal pages, root first.
  PageId DescendToLeaf(Key key, std::vector<PageId>* path);

  PageId NewNode(bool leaf);
  void SplitLeaf(PageId leaf, std::vector<PageId>& path);
  std::string ValidateNode(PageId page, int depth, int* leaf_depth,
                           const Key* low, const Key* high) const;

  std::vector<Node> nodes_;  // indexed by page ID; page 0 is unused
  PageId root_ = 1;
  int height_ = 1;
  std::uint64_t leaf_splits_ = 0;
  std::uint64_t internal_splits_ = 0;
  std::uint64_t range_keys_ = 0;
};

}  // namespace pageforge
