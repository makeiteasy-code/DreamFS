#pragma once
#include <string>
#include <vector>
#include "hash_table.hpp"

namespace dreamfs {
    class BloomFilter{
        std::vector<int> bits= std::vector<int>(1024, 0);

        size_t position(const std::string& s, int i) {
            return fnv1a_hash(std::to_string(i) + s) % bits.size();
        }

    public:
        void add(const std::string& s) {
            for (int i = 0; i < 3; i++) bits[position(s, i)] = 1;
        }

        bool mightContain(const std::string& s) {
            for (int i = 0; i < 3; i++)
                if (bits[position(s, i)] == 0) return 0;
            return 1;
        }
    };

}