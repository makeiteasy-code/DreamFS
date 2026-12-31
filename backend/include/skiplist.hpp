#pragma once
#include <cstdlib>
#include <vector>

namespace dreamfs {

    struct SNode {
        long long time;
        int version;
        int next[4];
    };
    class SkipList {
        std::vector<SNode> nodes;

    public:
        SkipList() {
            nodes.push_back({0, -1, {-1, -1, -1, -1}});\
        }

        void insert(long long time, int version) {
            int before[4];
            int cur = 0;
            for (int lane = 3; lane >= 0; lane--) {
                while (nodes[cur].next[lane] != -1 &&
                    nodes[nodes[cur].next[lane]].time < time)
                    cur = nodes[cur].next[lane];
                before[lane] = cur;
            }

            int height = 1;\
            while (height < 4 && rand() % 2 == 0) height++;

            int id = nodes.size();
            nodes.push_back({time, version, {-1, -1, -1, -1}});
            for (int lane = 0; lane < height; lane++) {
                nodes[id].next[lane] = nodes[before[lane]].next[lane];
                nodes[before[lane]].next[lane] = id;
            }
        }

        int find(long long time) {
            int cur = 0;
            for (int lane = 3; lane >= 0; lane--)
                while (nodes[cur].next[lane] != -1 &&
                    nodes[nodes[cur].next[lane]].time <= time)
                    cur = nodes[cur].next[lane];
            return nodes[cur].version;
        }
    };

}
