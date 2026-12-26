#include "config_store.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>

namespace dreamfs {

namespace {
std::string to_upper(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool parse_bool(const std::string& v, uint8_t& out) {
    if (v == "1" || v == "true" || v == "TRUE" || v == "on" || v == "ON") {
        out = 1;
        return true;
    }
    if (v == "0" || v == "false" || v == "FALSE" || v == "off" || v == "OFF") {
        out = 0;
        return true;
    }
    return false;
}

bool parse_u32(const std::string& v, uint32_t& out) {
    if (v.empty()) return false;
    char* end = nullptr;
    unsigned long val = std::strtoul(v.c_str(), &end, 10);
    if (*end != '\0') return false;
    out = static_cast<uint32_t>(val);
    return true;
}
} // namespace

ConfigStore::ConfigStore(const std::string& path) : file_path_(path) {
    set_defaults();
}

void ConfigStore::set_defaults() {
    std::memset(&cfg_, 0, sizeof(cfg_));
    cfg_.system_lock = 0;              // false
    cfg_.enforce_strict_acl = 1;       // true
    cfg_.allow_shared_writes = 1;      // true
    cfg_.default_role = 2;             // RO (0=ADMIN, 1=RW, 2=RO, 3=WO)
    cfg_.rate_limit_x = 20;
    cfg_.rate_window_y = 300;
    cfg_.max_file_size = 2097152;      // 2 MB
    cfg_.max_files_per_user = 50;
    cfg_.max_folder_depth = 10;
    cfg_.max_snapshots_per_file = 5;
}

bool ConfigStore::load_or_init() {
    std::ifstream in(file_path_, std::ios::binary);
    if (!in.good()) {
        set_defaults();
        return save();
    }

    FileHeader hdr{};
    in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
    if (!in || std::memcmp(hdr.magic, "DRFS", 4) != 0 || hdr.version != 1 || hdr.count < 1) {
        std::cerr << "warning: bad config.bin header, re-initializing defaults\n";
        set_defaults();
        return save();
    }

    ConfigRecord disk_cfg{};
    in.read(reinterpret_cast<char*>(&disk_cfg), sizeof(disk_cfg));
    if (!in) {
        std::cerr << "warning: truncated config.bin, re-initializing defaults\n";
        set_defaults();
        return save();
    }

    cfg_ = disk_cfg;
    return true;
}

bool ConfigStore::save() const {
    std::ofstream out(file_path_, std::ios::binary | std::ios::trunc);
    if (!out.good()) {
        std::cerr << "error: cannot open config.bin for writing: " << file_path_ << "\n";
        return false;
    }

    FileHeader hdr{};
    hdr.magic[0] = 'D';
    hdr.magic[1] = 'R';
    hdr.magic[2] = 'F';
    hdr.magic[3] = 'S';
    hdr.version = 1;
    hdr.count = 1;

    out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    out.write(reinterpret_cast<const char*>(&cfg_), sizeof(cfg_));
    out.flush();
    return out.good();
}

const ConfigRecord& ConfigStore::get() const {
    return cfg_;
}

ConfigRecord& ConfigStore::mutable_get() {
    return cfg_;
}

bool ConfigStore::set_by_key(const std::string& key, const std::string& value, std::string& err) {
    std::string k = to_upper(key);
    uint8_t b = 0;
    uint32_t u = 0;

    if (k == "SYSTEM_LOCK") {
        if (!parse_bool(value, b)) { err = "expected true/false"; return false; }
        cfg_.system_lock = b;
    } else if (k == "ENFORCE_STRICT_ACL") {
        if (!parse_bool(value, b)) { err = "expected true/false"; return false; }
        cfg_.enforce_strict_acl = b;
    } else if (k == "ALLOW_SHARED_WRITES") {
        if (!parse_bool(value, b)) { err = "expected true/false"; return false; }
        cfg_.allow_shared_writes = b;
    } else if (k == "DEFAULT_NEW_USER_ROLE") {
        std::string r = to_upper(value);
        if (r == "ADMIN") cfg_.default_role = 0;
        else if (r == "RW") cfg_.default_role = 1;
        else if (r == "RO") cfg_.default_role = 2;
        else if (r == "WO") cfg_.default_role = 3;
        else { err = "expected ADMIN, RW, RO, or WO"; return false; }
    } else if (k == "RATE_LIMIT_X") {
        if (!parse_u32(value, u) || u == 0) { err = "expected positive integer"; return false; }
        cfg_.rate_limit_x = u;
    } else if (k == "RATE_WINDOW_Y") {
        if (!parse_u32(value, u) || u == 0) { err = "expected positive seconds"; return false; }
        cfg_.rate_window_y = u;
    } else if (k == "MAX_FILE_SIZE") {
        if (!parse_u32(value, u) || u < 512) { err = "expected bytes >= 512"; return false; }
        cfg_.max_file_size = u;
    } else if (k == "MAX_FILES_PER_USER") {
        if (!parse_u32(value, u) || u == 0) { err = "expected positive integer"; return false; }
        cfg_.max_files_per_user = u;
    } else if (k == "MAX_FOLDER_DEPTH") {
        if (!parse_u32(value, u) || u == 0) { err = "expected positive integer"; return false; }
        cfg_.max_folder_depth = u;
    } else if (k == "MAX_SNAPSHOTS_PER_FILE") {
        if (!parse_u32(value, u) || u == 0) { err = "expected positive integer"; return false; }
        cfg_.max_snapshots_per_file = u;
    } else {
        err = "unknown config key";
        return false;
    }

    return save();
}

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Actually reads, creates, validates, and updates config.bin.
 * - std::ifstream / std::ofstream with std::ios::binary: Opens files as raw
 *   bytes instead of text so numbers don't get mangled.
 * - reinterpret_cast<char*>(&hdr): Treats a struct's memory as a raw byte
 *   buffer so we can write it straight to disk.
 * - std::ios::trunc: Wipes the old file when saving the updated 1-record
 *   config so we never leave stale bytes behind.
 * - set_by_key(): Validates user input (for example rejecting "banana" for
 *   RATE_LIMIT_X) before saving, so bad admin edits can't crash the server.
 */