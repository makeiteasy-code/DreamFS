#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "dir_bst.hpp"

namespace dreamfs {

struct FileIndexKey {
    uint64_t byte_size = 0;
    uint64_t modified_at = 0;
    uint32_t inode_id = 0;

    bool operator<(const FileIndexKey& o) const {
        if (byte_size != o.byte_size) return byte_size < o.byte_size;
        if (modified_at != o.modified_at) return modified_at < o.modified_at;
        return inode_id < o.inode_id;
    }
};

class FileAvlTree {
public:
    ~FileAvlTree() { clear(); }

    void insert(const FileIndexKey& key, const std::string& path) {
        root_ = insert_node(root_, key, path);
    }

    // Collects all files with byte_size in [min_bytes, max_bytes]
    void range_by_size(uint64_t min_bytes, uint64_t max_bytes,
                       std::vector<std::pair<FileIndexKey, std::string>>& out) const {
        range_node(root_, min_bytes, max_bytes, out);
    }

    void clear() {
        free_node(root_);
        root_ = nullptr;
    }

private:
    struct Node {
        FileIndexKey key;
        std::string path;
        int height = 1;
        Node* left = nullptr;
        Node* right = nullptr;
        Node(const FileIndexKey& k, const std::string& p) : key(k), path(p) {}
    };

    Node* root_ = nullptr;

    static int height(Node* n) { return n ? n->height : 0; }

    static int balance_factor(Node* n) {
        return n ? height(n->left) - height(n->right) : 0;
    }

    static void update_height(Node* n) {
        if (n) {
            n->height = 1 + std::max(height(n->left), height(n->right));
        }
    }

    static Node* rotate_right(Node* y) {
        Node* x = y->left;
        Node* t2 = x->right;
        x->right = y;
        y->left = t2;
        update_height(y);
        update_height(x);
        return x;
    }

    static Node* rotate_left(Node* x) {
        Node* y = x->right;
        Node* t2 = y->left;
        y->left = x;
        x->right = t2;
        update_height(x);
        update_height(y);
        return y;
    }

    static Node* insert_node(Node* node, const FileIndexKey& key, const std::string& path) {
        if (!node) return new Node(key, path);

        if (key < node->key) {
            node->left = insert_node(node->left, key, path);
        } else if (node->key < key) {
            node->right = insert_node(node->right, key, path);
        } else {
            node->path = path;
            return node;
        }

        update_height(node);
        int bf = balance_factor(node);

        // LL
        if (bf > 1 && key < node->left->key) return rotate_right(node);
        // RR
        if (bf < -1 && node->right->key < key) return rotate_left(node);
        // LR
        if (bf > 1 && node->left->key < key) {
            node->left = rotate_left(node->left);
            return rotate_right(node);
        }
        // RL
        if (bf < -1 && key < node->right->key) {
            node->right = rotate_right(node->right);
            return rotate_left(node);
        }
        return node;
    }

    static void range_node(Node* node, uint64_t lo, uint64_t hi,
                           std::vector<std::pair<FileIndexKey, std::string>>& out) {
        if (!node) return;
        if (node->key.byte_size >= lo) range_node(node->left, lo, hi, out);
        if (node->key.byte_size >= lo && node->key.byte_size <= hi) {
            out.push_back({node->key, node->path});
        }
        if (node->key.byte_size <= hi) range_node(node->right, lo, hi, out);
    }

    static void free_node(Node* node) {
        if (!node) return;
        free_node(node->left);
        free_node(node->right);
        delete node;
    }
};

enum class SortMode { NAME_ASC, SIZE_DESC, TIME_DESC };

inline bool comes_before(const DirEntry& a, const DirEntry& b, SortMode mode) {
    if (mode == SortMode::SIZE_DESC) {
        if (a.byte_size != b.byte_size) return a.byte_size > b.byte_size;
        return a.name < b.name;
    }
    if (mode == SortMode::TIME_DESC) {
        if (a.modified_at != b.modified_at) return a.modified_at > b.modified_at;
        return a.name < b.name;
    }
    return a.name < b.name;
}

inline void merge_sort_entries(std::vector<DirEntry>& items, size_t left, size_t right, SortMode mode) {
    if (left >= right) return;
    size_t mid = left + (right - left) / 2;
    merge_sort_entries(items, left, mid, mode);
    merge_sort_entries(items, mid + 1, right, mode);

    std::vector<DirEntry> merged;
    merged.reserve(right - left + 1);

    size_t i = left;
    size_t j = mid + 1;
    while (i <= mid && j <= right) {
        if (comes_before(items[i], items[j], mode)) {
            merged.push_back(items[i++]);
        } else {
            merged.push_back(items[j++]);
        }
    }
    while (i <= mid) merged.push_back(items[i++]);
    while (j <= right) merged.push_back(items[j++]);

    for (size_t k = 0; k < merged.size(); ++k) {
        items[left + k] = merged[k];
    }
}

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Keeps a balanced AVL tree of files by size/time (for
 *   find-size queries) and provides our own Merge Sort for ls / ls -S / ls -t.
 * - AVL rotations (LL, RR, LR, RL): Whenever one side gets too tall, rotations
 *   rebalance the tree so search stays O(log n) instead of turning into a line.
 * - merge_sort_entries(): Splits a list in half, sorts each half, and merges
 *   them back in O(n log n) time.
 */