#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "binary_format.hpp"

namespace dreamfs {

class DiskStore {
public:
    explicit DiskStore(const std::string& data_dir = "data");

    bool init();

    // Block linked-list operations (512B sectors in blocks.bin)
    int32_t write_chain(const uint8_t* bytes, size_t len);
    std::vector<uint8_t> read_chain(int32_t head_block, uint64_t expected_size) const;
    bool free_chain(int32_t head_block);

    // Index table (16B records in index.bin)
    bool upsert_index(uint32_t inode_id, uint64_t offset, uint8_t active);
    bool find_index(uint32_t inode_id, IndexRecord& out) const;

    // Append-only audit journal (64B records in audit.log)
    bool append_audit(uint64_t timestamp, uint32_t user_id, uint32_t target_inode,
                      uint8_t status, const std::string& command);

    size_t block_count() const { return blocks_.size(); }

private:
    std::string data_dir_;
    std::string blocks_path_;
    std::string index_path_;
    std::string audit_path_;

    // In-memory mirror of disk blocks (dynamic array backing the block pool)
    std::vector<BlockRecord> blocks_;
    std::vector<uint8_t> block_used_; // 0 = free, 1 = used

    bool load_blocks();
    bool save_block_at(int32_t block_id);
    int32_t alloc_block();
};

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Manages the raw 512-byte disk blocks, inode offset index,
 *   and append-only audit log on disk.
 * - write_chain() / read_chain(): Splits big files into 504-byte chunks and
 *   links them together with next_block pointers (like a singly linked list).
 * - free_chain(): Walks a file's block chain and marks those sectors free
 *   when a file is deleted.
 * - upsert_index() / find_index(): Stores where each inode lives in inodes.bin
 *   so we don't have to scan the whole file.
 * - append_audit(): Appends every command (OK or DENIED) to audit.log and
 *   never overwrites old history.
 */