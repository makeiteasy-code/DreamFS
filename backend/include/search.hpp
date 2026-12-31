#pragma once
#include <string>
#include <vector>
#include "dir_bst.hpp"

namespace dreamfs {

    inline uint32_t bfsFind(uint32_t start, std::string name,std::vector<DirEntry> getKids(uint32_t)){
        std::vector<uint32_t> folders;
        folders.push_back(start);

        for (int i = 0; i < folders.size(); i++) {
            std::vector<DirEntry> kids = getKids(folders[i]);
            for (DirEntry kid : kids) {
                if (kid.name == name) return kid.inode_id;
                if (kid.kind == 0) folders.push_back(kid.inode_id);
            }
        }
        return 0;
    }

    inline void dfsCollect(uint32_t folder, std::vector<uint32_t>& result,std::vector<DirEntry> getKids(uint32_t)) {
        std::vector<DirEntry> kids = getKids(folder);
        for (DirEntry kid : kids) {
            if(kid.kind == 0) dfsCollect(kid.inode_id, result, getKids);
            result.push_back(kid.inode_id);
        }
    }

}