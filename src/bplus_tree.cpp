#include "pageforge/bplus_tree.h"

#include <algorithm>
#include <sstream>

namespace pageforge {

BPlusTree::BPlusTree(PageTracker& tracker) : Index(tracker) {
  nodes_.resize(2);       // page 0 unused, page 1 = root
  nodes_[1].leaf = true;  // the root starts as an empty leaf
  // Creating the start page is not counted. The next new page ID is 2.
}

PageId BPlusTree::NewNode(bool leaf) {
  nodes_.emplace_back();
  nodes_.back().leaf = leaf;
  return static_cast<PageId>(nodes_.size() - 1);
}

std::size_t BPlusTree::ChildIndex(const Node& node, Key key) {
  // Keys are sorted, so "how many keys are <= key" is an upper bound.
  return static_cast<std::size_t>(
      std::upper_bound(node.keys.begin(), node.keys.end(), key) -
      node.keys.begin());
}

PageId BPlusTree::DescendToLeaf(Key key, std::vector<PageId>* path) {
  PageId page = root_;
  while (!nodes_[page].leaf) {
    tracker_.Read(page);
    if (path != nullptr) path->push_back(page);
    page = nodes_[page].children[ChildIndex(nodes_[page], key)];
  }
  return page;
}

bool BPlusTree::Get(Key key) {
  const PageId leaf = DescendToLeaf(key, nullptr);
  tracker_.Read(leaf);
  const auto& keys = nodes_[leaf].keys;
  const bool found = std::binary_search(keys.begin(), keys.end(), key);
  if (found) ++gets_found_;
  return found;
}

void BPlusTree::Insert(Key key) {
  std::vector<PageId> path;
  const PageId leaf = DescendToLeaf(key, &path);
  tracker_.Write(leaf);

  auto& keys = nodes_[leaf].keys;
  auto pos = std::lower_bound(keys.begin(), keys.end(), key);
  if (pos != keys.end() && *pos == key) {
    return;  // already there
  }
  keys.insert(pos, key);
  if (keys.size() > kMaxKeys) {
    SplitLeaf(leaf, path);
  }
}

void BPlusTree::SplitLeaf(PageId leaf, std::vector<PageId>& path) {
  // Leaf split: left keeps the first 3 keys, the new right leaf the last 2.
  // nodes_ may reallocate in NewNode, so only use indices across that call.
  const PageId right = NewNode(/*leaf=*/true);
  {
    Node& l = nodes_[leaf];
    Node& r = nodes_[right];
    r.keys.assign(l.keys.begin() + 3, l.keys.end());
    l.keys.resize(3);
    r.next = l.next;
    l.next = right;
  }
  ++leaf_splits_;
  tracker_.Write(right);

  Key separator = nodes_[right].keys.front();  // copied up
  PageId left_child = leaf;
  PageId right_child = right;

  // Internal steps, one level up at a time.
  while (true) {
    if (path.empty()) {
      // The node that split was the root: grow the tree by one level.
      const PageId new_root = NewNode(/*leaf=*/false);
      Node& r = nodes_[new_root];
      r.keys = {separator};
      r.children = {left_child, right_child};
      root_ = new_root;
      ++height_;
      tracker_.Write(new_root);
      return;
    }

    const PageId parent = path.back();
    path.pop_back();
    tracker_.Write(parent);
    {
      Node& p = nodes_[parent];
      // Insert the separator right after the pointer to the left child.
      const auto child_pos = static_cast<std::size_t>(
          std::find(p.children.begin(), p.children.end(), left_child) -
          p.children.begin());
      p.keys.insert(p.keys.begin() + child_pos, separator);
      p.children.insert(p.children.begin() + child_pos + 1, right_child);
      if (p.keys.size() <= kMaxKeys) {
        return;
      }
    }

    // Internal split: left keeps 2 keys, the middle key moves up, the new
    // right node takes the last 2 keys and the matching 3 children.
    const PageId new_node = NewNode(/*leaf=*/false);
    Node& p = nodes_[parent];
    Node& n = nodes_[new_node];
    separator = p.keys[2];
    n.keys.assign(p.keys.begin() + 3, p.keys.end());
    n.children.assign(p.children.begin() + 3, p.children.end());
    p.keys.resize(2);
    p.children.resize(3);
    ++internal_splits_;
    tracker_.Write(new_node);

    left_child = parent;
    right_child = new_node;
  }
}

bool BPlusTree::Delete(Key key) {
  const PageId leaf = DescendToLeaf(key, nullptr);
  auto& keys = nodes_[leaf].keys;
  auto pos = std::lower_bound(keys.begin(), keys.end(), key);
  if (pos == keys.end() || *pos != key) {
    tracker_.Read(leaf);
    return false;
  }
  keys.erase(pos);  // lazy: no borrowing or merging, even if the leaf empties
  tracker_.Write(leaf);
  return true;
}

std::uint64_t BPlusTree::RangeScan(Key lo, Key hi) {
  std::uint64_t count = 0;
  PageId leaf = DescendToLeaf(lo, nullptr);
  tracker_.Read(leaf);
  while (true) {
    bool passed_hi = false;
    for (Key k : nodes_[leaf].keys) {
      if (k > hi) {
        passed_hi = true;  // stop at the first key above hi
        break;
      }
      if (k >= lo) ++count;
    }
    if (passed_hi || nodes_[leaf].next == kNoPage) break;
    leaf = nodes_[leaf].next;
    tracker_.Read(leaf);
  }
  range_keys_ += count;
  return count;
}

std::string BPlusTree::StructureLine() const {
  std::ostringstream out;
  out << "btree," << height_ << ',' << NumNodes() << ',' << leaf_splits_ << ','
      << internal_splits_ << ',' << gets_found_ << ',' << range_keys_ << ','
      << Accesses();
  return out.str();
}

std::vector<PageId> BPlusTree::LeafChain() const {
  PageId page = root_;
  while (!nodes_[page].leaf) page = nodes_[page].children.front();
  std::vector<PageId> chain;
  for (; page != kNoPage; page = nodes_[page].next) chain.push_back(page);
  return chain;
}

std::string BPlusTree::Validate() const {
  int leaf_depth = -1;
  std::string err = ValidateNode(root_, 1, &leaf_depth, nullptr, nullptr);
  if (!err.empty()) return err;
  if (leaf_depth != height_) return "height does not match leaf depth";

  // The leaf chain must visit every key once, in ascending order.
  bool first = true;
  Key prev = 0;
  for (PageId leaf : LeafChain()) {
    for (Key k : nodes_[leaf].keys) {
      if (!first && k <= prev) return "leaf chain is not strictly ascending";
      prev = k;
      first = false;
    }
  }
  return "";
}

std::string BPlusTree::ValidateNode(PageId page, int depth, int* leaf_depth,
                                    const Key* low, const Key* high) const {
  const Node& n = nodes_[page];
  const std::string where = "page " + std::to_string(page) + ": ";
  if (n.keys.size() > kMaxKeys) return where + "more than 4 keys";
  if (!std::is_sorted(n.keys.begin(), n.keys.end())) return where + "keys not sorted";
  for (Key k : n.keys) {
    if ((low != nullptr && k < *low) || (high != nullptr && k >= *high)) {
      return where + "key outside its separator range";
    }
  }
  if (n.leaf) {
    if (*leaf_depth == -1) *leaf_depth = depth;
    if (*leaf_depth != depth) return where + "leaves at different depths";
    return "";
  }
  if (n.children.size() != n.keys.size() + 1) return where + "bad child count";
  for (std::size_t i = 0; i < n.children.size(); ++i) {
    const Key* lo = (i == 0) ? low : &n.keys[i - 1];
    const Key* hi = (i == n.keys.size()) ? high : &n.keys[i];
    std::string err = ValidateNode(n.children[i], depth + 1, leaf_depth, lo, hi);
    if (!err.empty()) return err;
  }
  return "";
}

}  // namespace pageforge
