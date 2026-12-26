#include "disk_store.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>

namespace dreamfs {

namespace {
bool read_header(const std::string& path, FileHeader& hdr) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) return false;
    in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
    return in.good() && std::memcmp(hdr.magic, "DRFS", 4) == 0 && hdr.version == 1;
}

bool write_header(const std::string& path, uint32_t count) {
    std::fstream io(path, std::ios::binary | std::ios::in | std::ios::out);
    if (!io.good()) {
        std::ofstream create(path, std::ios::binary | std::ios::trunc);
        if (!create.good()) return false;
        FileHeader hdr{{'D', 'R', 'F', 'S'}, 1, count};
        create.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
        return create.good();
    }
    FileHeader hdr{{'D', 'R', 'F', 'S'}, 1, count};
    io.seekp(0, std::ios::beg);
    io.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    return io.good();
}
} // namespace

DiskStore::DiskStore(const std::string& data_dir)
    : data_dir_(data_dir),
      blocks_path_(data_dir + "/blocks.bin"),
      index_path_(data_dir + "/index.bin"),
      audit_path_(data_dir + "/audit.log") {}

bool DiskStore::init() {
    FileHeader hdr{};
    if (!read_header(blocks_path_, hdr)) {
        if (!write_header(blocks_path_, 0)) return false;
    }
    if (!read_header(index_path_, hdr)) {
        if (!write_header(index_path_, 0)) return false;
    }
    if (!read_header(audit_path_, hdr)) {
        if (!write_header(audit_path_, 0)) return false;
    }
    return load_blocks();
}

bool DiskStore::load_blocks() {
    blocks_.clear();
    block_used_.clear();

    std::ifstream in(blocks_path_, std::ios::binary);
    if (!in.good()) return false;

    FileHeader hdr{};
    in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
    if (!in.good()) return false;

    blocks_.resize(hdr.count);
    block_used_.assign(hdr.count, 0);

    for (uint32_t i = 0; i < hdr.count; ++i) {
        in.read(reinterpret_cast<char*>(&blocks_[i]), sizeof(BlockRecord));
        if (!in.good()) return false;
        // Treat any block with active_len > 0 or next_block != -1 as in-use for now;
        // step 9's min-heap will refine free-block tracking.
        if (blocks_[i].active_len > 0 || blocks_[i].next_block != -1) {
            block_used_[i] = 1;
        }
    }
    return true;
}

bool DiskStore::save_block_at(int32_t block_id) {
    if (block_id < 0 || static_cast<size_t>(block_id) >= blocks_.size()) return false;

    std::fstream io(blocks_path_, std::ios::binary | std::ios::in | std::ios::out);
    if (!io.good()) return false;

    std::streamoff off = static_cast<std::streamoff>(sizeof(FileHeader)) +
                         static_cast<std::streamoff>(block_id) * sizeof(BlockRecord);
    io.seekp(off, std::ios::beg);
    io.write(reinterpret_cast<const char*>(&blocks_[block_id]), sizeof(BlockRecord));
    io.flush();
    return io.good();
}

int32_t DiskStore::alloc_block() {
    for (size_t i = 0; i < block_used_.size(); ++i) {
        if (block_used_[i] == 0) {
            block_used_[i] = 1;
            std::memset(&blocks_[i], 0, sizeof(BlockRecord));
            blocks_[i].next_block = -1;
            return static_cast<int32_t>(i);
        }
    }

    BlockRecord rec{};
    rec.next_block = -1;
    blocks_.push_back(rec);
    block_used_.push_back(1);
    int32_t id = static_cast<int32_t>(blocks_.size() - 1);

    if (!write_header(blocks_path_, static_cast<uint32_t>(blocks_.size()))) return -1;
    if (!save_block_at(id)) return -1;
    return id;
}

int32_t DiskStore::write_chain(const uint8_t* bytes, size_t len) {
    if (len == 0) {
        int32_t id = alloc_block();
        if (id < 0) return -1;
        blocks_[id].active_len = 0;
        blocks_[id].next_block = -1;
        save_block_at(id);
        return id;
    }

    const size_t chunk_cap = sizeof(BlockRecord::data); // 504 bytes
    size_t offset = 0;
    int32_t head = -1;
    int32_t prev = -1;

    while (offset < len) {
        int32_t id = alloc_block();
        if (id < 0) {
            if (head != -1) free_chain(head);
            return -1;
        }
        if (head == -1) head = id;

        size_t take = std::min(chunk_cap, len - offset);
        std::memset(blocks_[id].data, 0, chunk_cap);
        std::memcpy(blocks_[id].data, bytes + offset, take);
        blocks_[id].active_len = static_cast<uint32_t>(take);
        blocks_[id].next_block = -1;

        if (prev != -1) {
            blocks_[prev].next_block = id;
            save_block_at(prev);
        }
        save_block_at(id);

        prev = id;
        offset += take;
    }
    return head;
}

std::vector<uint8_t> DiskStore::read_chain(int32_t head_block, uint64_t expected_size) const {
    std::vector<uint8_t> out;
    out.reserve(static_cast<size_t>(expected_size));

    int32_t cur = head_block;
    while (cur >= 0 && static_cast<size_t>(cur) < blocks_.size()) {
        const BlockRecord& blk = blocks_[cur];
        uint32_t n = std::min<uint32_t>(blk.active_len, sizeof(blk.data));
        out.insert(out.end(), blk.data, blk.data + n);
        cur = blk.next_block;
    }
    if (out.size() > expected_size) {
        out.resize(static_cast<size_t>(expected_size));
    }
    return out;
}

bool DiskStore::free_chain(int32_t head_block) {
    int32_t cur = head_block;
    while (cur >= 0 && static_cast<size_t>(cur) < blocks_.size()) {
        int32_t next = blocks_[cur].next_block;
        std::memset(&blocks_[cur], 0, sizeof(BlockRecord));
        blocks_[cur].next_block = -1;
        block_used_[cur] = 0;
        save_block_at(cur);
        cur = next;
    }
    return true;
}

bool DiskStore::upsert_index(uint32_t inode_id, uint64_t offset, uint8_t active) {
    FileHeader hdr{};
    if (!read_header(index_path_, hdr)) return false;

    std::fstream io(index_path_, std::ios::binary | std::ios::in | std::ios::out);
    if (!io.good()) return false;

    for (uint32_t i = 0; i < hdr.count; ++i) {
        std::streamoff pos = static_cast<std::streamoff>(sizeof(FileHeader)) +
                             static_cast<std::streamoff>(i) * sizeof(IndexRecord);
        IndexRecord rec{};
        io.seekg(pos, std::ios::beg);
        io.read(reinterpret_cast<char*>(&rec), sizeof(rec));
        if (rec.inode_id == inode_id) {
            rec.offset = offset;
            rec.active = active;
            io.seekp(pos, std::ios::beg);
            io.write(reinterpret_cast<const char*>(&rec), sizeof(rec));
            io.flush();
            return io.good();
        }
    }

    IndexRecord rec{};
    rec.inode_id = inode_id;
    rec.offset = offset;
    rec.active = active;

    std::streamoff end_pos = static_cast<std::streamoff>(sizeof(FileHeader)) +
                             static_cast<std::streamoff>(hdr.count) * sizeof(IndexRecord);
    io.seekp(end_pos, std::ios::beg);
    io.write(reinterpret_cast<const char*>(&rec), sizeof(rec));
    if (!io.good()) return false;
    io.flush();

    return write_header(index_path_, hdr.count + 1);
}

bool DiskStore::find_index(uint32_t inode_id, IndexRecord& out) const {
    FileHeader hdr{};
    if (!read_header(index_path_, hdr)) return false;

    std::ifstream in(index_path_, std::ios::binary);
    if (!in.good()) return false;
    in.seekg(sizeof(FileHeader), std::ios::beg);

    for (uint32_t i = 0; i < hdr.count; ++i) {
        IndexRecord rec{};
        in.read(reinterpret_cast<char*>(&rec), sizeof(rec));
        if (!in.good()) return false;
        if (rec.inode_id == inode_id && rec.active != 0) {
            out = rec;
            return true;
        }
    }
    return false;
}

bool DiskStore::append_audit(uint64_t timestamp, uint32_t user_id, uint32_t target_inode,
                             uint8_t status, const std::string& command) {
    FileHeader hdr{};
    if (!read_header(audit_path_, hdr)) return false;

    AuditRecord rec{};
    rec.timestamp = timestamp;
    rec.user_id = user_id;
    rec.target_inode = target_inode;
    rec.status = status;
    std::snprintf(rec.command, sizeof(rec.command), "%s", command.c_str());

    std::fstream io(audit_path_, std::ios::binary | std::ios::in | std::ios::out);
    if (!io.good()) return false;

    std::streamoff end_pos = static_cast<std::streamoff>(sizeof(FileHeader)) +
                             static_cast<std::streamoff>(hdr.count) * sizeof(AuditRecord);
    io.seekp(end_pos, std::ios::beg);
    io.write(reinterpret_cast<const char*>(&rec), sizeof(rec));
    if (!io.good()) return false;
    io.flush();

    return write_header(audit_path_, hdr.count + 1);
}

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Implements DiskStore, which reads/writes multi-block files,
 *   updates index.bin, and appends entries to audit.log.
 * - read_header() / write_header(): Checks the 12-byte DRFS header and updates
 *   the record count whenever a new block, index entry, or log entry is added.
 * - alloc_block(): Reuses a freed block if one exists; otherwise grows blocks.bin.
 * - write_chain(): Example: a 1200-byte file becomes 3 blocks (504 + 504 + 192)
 *   linked with next_block pointers.
 * - append_audit(): Always seeks to the end of audit.log so past security
 *   events are never erased.
 */