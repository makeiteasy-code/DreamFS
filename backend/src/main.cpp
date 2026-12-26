#include <iostream>
#include <string>
#include "binary_format.hpp"
#include "config_store.hpp"
#include "hash_table.hpp"
#include "disk_store.hpp"

int main() {
    dreamfs::ConfigStore cfg("data/config.bin");
    if (!cfg.load_or_init()) {
        std::cerr << "failed to init config.bin\n";
        return 1;
    }
    
    dreamfs::HashTable<uint32_t> sessions;
    sessions.insert_or_assign("tok_root_1", 1);
    sessions.insert_or_assign("tok_ali_2", 2);
    uint32_t uid = 0;
    if (sessions.get("tok_ali_2", uid)) {
        std::cout << "HashTable check ok, uid=" << uid << "\n";
    }

    dreamfs::DiskStore disk("data");
    if (disk.init()) {
        std::string sample = "hello from dreamfs chained blocks!";
        int32_t head = disk.write_chain(reinterpret_cast<const uint8_t*>(sample.data()), sample.size());
        auto back = disk.read_chain(head, sample.size());
        disk.upsert_index(1, 12, 1);
        disk.append_audit(1700000000ULL, 1, 1, 1, "touch hello.txt");
        std::cout << "DiskStore ok, blocks=" << disk.block_count()
                  << " read=" << std::string(back.begin(), back.end()) << "\n";
    }   

    const auto& c = cfg.get();
    std::cout << "DreamFS config loaded\n";
    std::cout << "SYSTEM_LOCK=" << static_cast<int>(c.system_lock)
              << " RATE_LIMIT_X=" << c.rate_limit_x
              << " RATE_WINDOW_Y=" << c.rate_window_y << "s\n";

    std::string err;
    if (cfg.set_by_key("SYSTEM_LOCK", "true", err)) {
        std::cout << "Updated SYSTEM_LOCK=1 and saved to disk\n";
    } else {
        std::cout << "Update failed: " << err << "\n";
    }
    return 0;
}

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Smoke-tests config.bin creation, header checking, and live
 *   updates.
 * - load_or_init(): First run creates data/config.bin; second run reloads
 *   what was saved.
 * - set_by_key(): Proves changing a setting immediately writes to disk so a
 *   server restart keeps the new value.
 */