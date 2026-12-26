#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dreamfs {

// Simple 64-bit FNV-1a hash so we don't depend on STL hashers
inline uint64_t fnv1a_hash(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

template <typename V>
class HashTable {
public:
    explicit HashTable(size_t initial_cap = 16)
        : buckets_(initial_cap < 8 ? 8 : initial_cap), count_(0), tombstones_(0) {}

    bool insert_or_assign(const std::string& key, const V& value) {
        if (needs_rehash()) {
            rehash(buckets_.size() * 2);
        }

        size_t cap = buckets_.size();
        size_t idx = static_cast<size_t>(fnv1a_hash(key) % cap);
        size_t first_tomb = cap;

        for (size_t step = 0; step < cap; ++step) {
            size_t i = (idx + step) % cap;
            Slot& slot = buckets_[i];

            if (slot.state == State::EMPTY) {
                size_t target = (first_tomb != cap) ? first_tomb : i;
                if (first_tomb != cap) {
                    --tombstones_;
                }
                buckets_[target].key = key;
                buckets_[target].value = value;
                buckets_[target].state = State::OCCUPIED;
                ++count_;
                return true;
            }
            if (slot.state == State::TOMBSTONE) {
                if (first_tomb == cap) {
                    first_tomb = i;
                }
            } else if (slot.key == key) {
                slot.value = value;
                return true;
            }
        }

        rehash(cap * 2);
        return insert_or_assign(key, value);
    }

    bool get(const std::string& key, V& out) const {
        size_t idx = find_slot(key);
        if (idx == buckets_.size()) return false;
        out = buckets_[idx].value;
        return true;
    }

    V* get_ptr(const std::string& key) {
        size_t idx = find_slot(key);
        if (idx == buckets_.size()) return nullptr;
        return &buckets_[idx].value;
    }

    bool erase(const std::string& key) {
        size_t idx = find_slot(key);
        if (idx == buckets_.size()) return false;
        buckets_[idx].state = State::TOMBSTONE;
        --count_;
        ++tombstones_;
        return true;
    }

    size_t size() const { return count_; }
    size_t capacity() const { return buckets_.size(); }

private:
    enum class State : uint8_t { EMPTY, OCCUPIED, TOMBSTONE };

    struct Slot {
        std::string key;
        V value;
        State state = State::EMPTY;
    };

    std::vector<Slot> buckets_;
    size_t count_;
    size_t tombstones_;

    bool needs_rehash() const {
        return (count_ + tombstones_ + 1) * 10 >= buckets_.size() * 7;
    }

    size_t find_slot(const std::string& key) const {
        size_t cap = buckets_.size();
        size_t idx = static_cast<size_t>(fnv1a_hash(key) % cap);

        for (size_t step = 0; step < cap; ++step) {
            size_t i = (idx + step) % cap;
            const Slot& slot = buckets_[i];
            if (slot.state == State::EMPTY) return cap;
            if (slot.state == State::OCCUPIED && slot.key == key) return i;
        }
        return cap;
    }

    void rehash(size_t new_cap) {
        std::vector<Slot> old = buckets_;
        buckets_.clear();
        buckets_.resize(new_cap);
        count_ = 0;
        tombstones_ = 0;

        for (const Slot& slot : old) {
            if (slot.state == State::OCCUPIED) {
                insert_or_assign(slot.key, slot.value);
            }
        }
    }
};

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Implements our own hash table from scratch (no std::unordered_map).
 *   We will reuse it for username -> user record, token -> session, and
 *   "user:inode" -> cached permission mask.
 * - fnv1a_hash(): Turns a string key into a big integer index.
 * - Linear probing: If two keys land on the same bucket, we check the next
 *   bucket (i + 1) % cap until we find a match or an empty slot.
 * - TOMBSTONE: When we delete a key, we mark the slot as TOMBSTONE instead of
 *   EMPTY so lookup chains don't break in the middle.
 * - rehash(): Once the table gets ~70% full, we double the array size and
 *   re-insert active items so lookups stay fast (O(1) average).
 */