#pragma once
#include <cstdint>

// pragma pack(push, 1) stops the compiler from inserting hidden alignment padding, and static_assert
// verifies the exact byte sizes at compile time.

namespace dreamfs {
    // packed so struct sizes match the proposal byte-for-byte across machines
    #pragma pack(push, 1)

    struct FileHeader {
        char magic[4];       // "DRFS"
        uint32_t version;    // 1
        uint32_t count;      // how many records are in this file
    };

    struct UserRecord {      // 96 bytes
        uint32_t user_id;
        char username[24];
        uint8_t salt[16];
        uint8_t pass_hash[32];
        uint8_t role_flag;   // 0=admin, 1=rw, 2=ro, 3=wo
        uint8_t pad1[3];
        uint64_t quota_used;
        uint32_t win_ops;
        uint32_t pad2;       // or keep win_start as uint64_t and shrink username/hash
    };

    struct InodeRecord {     // 128 bytes
        uint32_t inode_id;
        char name[44];
        uint8_t kind;        // 0=dir, 1=text, 2=img, 3=pdf
        uint8_t pad1[3];
        uint32_t owner_id;
        uint32_t parent_id;
        uint32_t mode_mask;
        uint64_t byte_size;
        int32_t head_block;
        uint64_t created_at;
        uint64_t modified_at;
        uint8_t active;
        uint8_t pad2[35];    // 19 + 16 = 35 so total is 128
    };

    struct AclRecord {       // 24 bytes
        uint32_t inode_id;
        uint32_t target_user_id;
        uint32_t perm_mask;
        uint32_t granted_by;
        uint8_t pad[8];
    };

    struct BlockRecord {     // 512 bytes
        uint8_t data[504];
        int32_t next_block;
        uint32_t active_len;
    };

    struct IndexRecord {     // 16 bytes
        uint32_t inode_id;
        uint64_t offset;
        uint8_t active;
        uint8_t pad[3];
    };

    struct AuditRecord {     // 64 bytes
        uint64_t timestamp;
        uint32_t user_id;
        uint32_t target_inode;
        uint8_t status;      // 1=ok, 0=denied
        uint8_t pad[3];
        char command[44];
    };

    struct ConfigRecord {    // 48 bytes
        uint8_t system_lock;
        uint8_t enforce_strict_acl;
        uint8_t allow_shared_writes;
        uint8_t default_role;
        uint32_t rate_limit_x;
        uint32_t rate_window_y;
        uint32_t max_file_size;
        uint32_t max_files_per_user;
        uint32_t max_folder_depth;
        uint32_t max_snapshots_per_file;
        uint8_t pad[20];     // 8 + 12 = 20 so total is 48
    };

    #pragma pack(pop)

    // compile-time guard so we catch accidental padding bugs early
    static_assert(sizeof(FileHeader) == 12, "bad FileHeader size");
    static_assert(sizeof(UserRecord) == 96, "bad UserRecord size");
    static_assert(sizeof(InodeRecord) == 128, "bad InodeRecord size");
    static_assert(sizeof(AclRecord) == 24, "bad AclRecord size");
    static_assert(sizeof(BlockRecord) == 512, "bad BlockRecord size");
    static_assert(sizeof(IndexRecord) == 16, "bad IndexRecord size");
    static_assert(sizeof(AuditRecord) == 64, "bad AuditRecord size");
    static_assert(sizeof(ConfigRecord) == 48, "bad ConfigRecord size");

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Defines the exact byte layout for every binary file DreamFS
 *   saves on disk (users, files/inodes, permissions, 512B blocks, index, logs, config).
 * - #pragma once: Tells the compiler "only include this file once" so you don't
 *   get duplicate-definition errors.
 * - namespace dreamfs: Puts our names inside a box called dreamfs so they won't
 *   clash with other libraries.
 * - uint32_t / uint64_t / int32_t: Fixed-size integers. Example: uint32_t is
 *   always 4 bytes, whereas plain int can vary.
 * - #pragma pack(push, 1) & pop: Turns off invisible compiler padding bytes.
 *   Example: without packing, a 1-byte flag next to a 4-byte number might get
 *   3 empty bytes added, breaking file offsets.
 * - FileHeader: The 12-byte sticker at the front of a binary file ("DRFS",
 *   version, how many records exist).
 * - UserRecord / InodeRecord / AclRecord / IndexRecord / AuditRecord / ConfigRecord:
 *   Fixed-size rows, like Excel rows with strict column widths.
 * - BlockRecord: One 512-byte disk chunk (504 bytes of file data + next block
 *   pointer + how many bytes are actually used).
 * - pad / pad1 / pad2: Spare filler bytes so every struct hits its target size.
 * - static_assert: A compile-time check. If someone breaks a struct size,
 *   g++ refuses to compile instead of corrupting binary files later.
 */