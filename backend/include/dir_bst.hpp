#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace dreamfs {

struct DirEntry {
    uint32_t inode_id = 0;
    std::string name;
    uint8_t kind = 0;        // 0=dir, 1=text, 2=img, 3=pdf
    uint64_t byte_size = 0;
    uint64_t modified_at = 0;
    uint32_t owner_id = 0;
};

class DirBST {
public:
    ~DirBST() { clear(); }

    void insert(const DirEntry& entry) {
        root_ = insert_node(root_, entry);
    }

    const DirEntry* find(const std::string& name) const {
        Node* cur = root_;
        while (cur) {
            if (name == cur->entry.name) return &cur->entry;
            cur = (name < cur->entry.name) ? cur->left : cur->right;
        }
        return nullptr;
    }

    bool erase(const std::string& name) {
        bool removed = false;
        root_ = erase_node(root_, name, removed);
        return removed;
    }

    // In-order gives entries sorted alphabetically by name
    void collect_inorder(std::vector<DirEntry>& out) const {
        collect_inorder_node(root_, out);
    }

    void clear() {
        free_node(root_);
        root_ = nullptr;
    }

private:
    struct Node {
        DirEntry entry;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const DirEntry& e) : entry(e) {}
    };

    Node* root_ = nullptr;

    static Node* insert_node(Node* node, const DirEntry& entry) {
        if (!node) return new Node(entry);
        if (entry.name < node->entry.name) {
            node->left = insert_node(node->left, entry);
        } else if (entry.name > node->entry.name) {
            node->right = insert_node(node->right, entry);
        } else {
            node->entry = entry; // update metadata if same name
        }
        return node;
    }

    static Node* min_node(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    static Node* erase_node(Node* node, const std::string& name, bool& removed) {
        if (!node) return nullptr;
        if (name < node->entry.name) {
            node->left = erase_node(node->left, name, removed);
        } else if (name > node->entry.name) {
            node->right = erase_node(node->right, name, removed);
        } else {
            removed = true;
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                Node* l = node->left;
                delete node;
                return l;
            }
            Node* succ = min_node(node->right);
            node->entry = succ->entry;
            node->right = erase_node(node->right, succ->entry.name, removed);
        }
        return node;
    }

    static void collect_inorder_node(Node* node, std::vector<DirEntry>& out) {
        if (!node) return;
        collect_inorder_node(node->left, out);
        out.push_back(node->entry);
        collect_inorder_node(node->right, out);
    }

    static void free_node(Node* node) {
        if (!node) return;
        free_node(node->left);
        free_node(node->right);
        delete node;
    }
};

// Pre-order traversal (root -> children) for `tree` output
inline void traverse_preorder(
    uint32_t inode_id,
    int depth,
    const std::function<std::vector<DirEntry>(uint32_t)>& get_children,
    const std::function<void(const DirEntry&, int)>& visit,
    const DirEntry& self = DirEntry{}
) {
    if (inode_id != 0) {
        visit(self, depth);
    }
    std::vector<DirEntry> children = get_children(inode_id);
    for (const auto& child : children) {
        if (child.kind == 0) {
            traverse_preorder(child.inode_id, depth + 1, get_children, visit, child);
        } else {
            visit(child, depth + 1);
        }
    }
}

// Post-order traversal (children -> root) for `du` total folder size
inline uint64_t traverse_postorder_size(
    uint32_t inode_id,
    const std::function<std::vector<DirEntry>(uint32_t)>& get_children
) {
    uint64_t total = 0;
    std::vector<DirEntry> children = get_children(inode_id);
    for (const auto& child : children) {
        if (child.kind == 0) {
            total += traverse_postorder_size(child.inode_id, get_children);
        } else {
            total += child.byte_size;
        }
    }
    return total;
}

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Stores each folder's children in a Binary Search Tree (BST)
 *   for fast filename lookup, and provides pre-order / post-order tree walks.
 * - DirBST: Smaller names go left, bigger names go right. Finding "notes.txt"
 *   skips half the folder each step instead of scanning every file.
 * - erase(): Handles 0, 1, or 2 children (using the smallest node in the
 *   right subtree when 2 children exist).
 * - traverse_preorder(): Prints a folder tree top-down (parent before kids).
 * - traverse_postorder_size(): Adds up child file sizes before returning a
 *   parent folder's total size for `du`.
 */