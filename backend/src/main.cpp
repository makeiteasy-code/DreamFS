#include <iostream>
#include <string>
#include <chrono>
#include <thread>
#include "stack.hpp"
#include "heap.hpp"
#include "bloom.hpp"
#include "search.hpp"
#include "huffman.hpp"
#include "skiplist.hpp"
#include "binary_format.hpp"
#include "config_store.hpp"
#include "hash_table.hpp"
#include "disk_store.hpp"
#include "request_queue.hpp"
#include "dir_bst.hpp"
#include "avl_sort.hpp"

std::vector<dreamfs::DirEntry> testKids(uint32_t id) {
    std::vector<dreamfs::DirEntry> k;
    if (id == 1) k = {{2, "docs", 0, 0, 0, 1}, {3, "a.txt", 1, 10, 0, 1}};
    if (id == 2) k = {{4, "b.txt", 1, 10, 0, 1}};
    return k;
}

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
        std::cout << "DiskStore ok, blocks=" << disk.block_count() << " read=" << std::string(back.begin(), back.end()) << "\n";
    }

    dreamfs::CircularRequestQueue q(16);
    dreamfs::SingleWorker worker(q, [](const dreamfs::CommandRequest& req) {
        return "ran:" + req.command;
    });
    worker.start();

    dreamfs::Stack<std::string> dir_stack;
    dir_stack.push("/home/hassaan");
    dir_stack.push("/shared");
    std::string prev_dir;
    if (dir_stack.pop(prev_dir)) {
        std::cout << "Stack ok, popped=" << prev_dir << "\n";
    }

    dreamfs::MinHeap minh;
    dreamfs::MaxHeap maxh;
    for (int x : {5, 2, 9}) {
        minh.push(x);
        maxh.push(x);
    }
    std::cout << "Heap ok, min=" << minh.pop() << " max=" << maxh.pop() << "\n";
    dreamfs::DirBST root_dir;

    std::cout << "BFS ok, id=" << dreamfs::bfsFind(1, "b.txt", testKids) << "\n";
    std::vector<uint32_t> order;
    dreamfs::dfsCollect(1, order, testKids);
    std::cout << "DFS ok, order=";
    for (uint32_t id : order) std::cout << id << " ";
    std::cout << "\n";

    dreamfs::BloomFilter bloom;
    bloom.add("a.txt");
    std::cout << "Bloom ok, a.txt=" << bloom.mightContain("a.txt")<< " zzz=" << bloom.mightContain("zzz") << "\n";

    std::string msg = "hello hello hello";
    dreamfs::Compressed z = dreamfs::compress(msg);
    std::cout << "Huffman ok=" << (dreamfs::decompress(z) == msg)
    << " size " << msg.size() << " -> " << z.bytes.size() << "\n";

    dreamfs::SkipList versions;
    versions.insert(100, 1);
    versions.insert(300, 3);
    versions.insert(200, 2);
    std::cout << "SkipList ok, at250=" << versions.find(250)<< " at50=" << versions.find(50) << "\n";


    root_dir.insert({2, "readme.md", 1, 400, 100, 1});
    root_dir.insert({3, "projects", 0, 0, 101, 1});
    root_dir.insert({4, "app.cpp", 1, 1200, 102, 1});

    const dreamfs::DirEntry* found = root_dir.find("app.cpp");
    uint64_t du_sum = dreamfs::traverse_postorder_size(1, [&](uint32_t id) {
        std::vector<dreamfs::DirEntry> kids;
        if (id == 1) root_dir.collect_inorder(kids);
        return kids;
    });
    std::cout << "DirBST ok, found=" << (found ? found->name : "none") << " du_sum=" << du_sum << "\n";

    dreamfs::FileAvlTree avl;
    avl.insert({200, 100, 2}, "/a.txt");
    avl.insert({5000, 200, 3}, "/big.pdf");
    avl.insert({900, 150, 4}, "/notes.md");

    std::vector<std::pair<dreamfs::FileIndexKey, std::string>> hits;
    avl.range_by_size(500, 6000, hits);

    std::vector<dreamfs::DirEntry> entries = {
        {2, "a.txt", 1, 200, 100, 1},
        {3, "big.pdf", 3, 5000, 200, 1},
        {4, "notes.md", 1, 900, 150, 1}
    };
    dreamfs::merge_sort_entries(entries, 0, entries.size() - 1, dreamfs::SortMode::SIZE_DESC);
    std::cout << "AVL+MergeSort ok, range_hits=" << hits.size() << " largest=" << entries[0].name << "\n";

    std::string out1, out2;
    q.enqueue({1, "t1", "pwd", "", [&](const std::string& r) { out1 = r; }});
    q.enqueue({1, "t1", "ls -l", "", [&](const std::string& r) { out2 = r; }});

    // Wait briefly for the worker thread in this smoke test
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    std::cout << "Worker ok: " << out1 << " | " << out2 << "\n";
    worker.stop();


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