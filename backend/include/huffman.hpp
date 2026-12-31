#pragma once
#include <string>
#include <vector>

namespace dreamfs {

    struct HNode { int weight; int left; int right; char ch; };

    struct Compressed {
        int f[256] = {0};
        std::vector<unsigned char> bytes;
        int bitCount = 0;
    };

    inline int buildTree(const int f[], std::vector<HNode>& t) {
        std::vector<int> open;
        for (int c = 0; c < 256; c++)
            if (f[c] > 0) {
                open.push_back(t.size());
                t.push_back({f[c], -1, -1, (char)c});
            }
        while (open.size() > 1) {
            int pick[2];
            for (int k = 0; k < 2; k++) {
                int best = 0;
                for (int i = 1; i < (int)open.size(); i++)
                    if (t[open[i]].weight < t[open[best]].weight) best = i;
                pick[k] = open[best];
                open.erase(open.begin() + best);
            }
            open.push_back(t.size());
            t.push_back({t[pick[0]].weight + t[pick[1]].weight, pick[0], pick[1], 0});
        }
        return open.empty() ? -1 : open[0];
    }

    inline void makeCodes(const std::vector<HNode>& t, int i, std::string path,std::vector<std::string>& codes) {
        if (t[i].left == -1) {
            codes[(unsigned char)t[i].ch] = path.empty() ? "0" : path;
            return;
        }
        makeCodes(t, t[i].left, path + "0", codes);
        makeCodes(t, t[i].right, path + "1", codes);
    }

    inline Compressed compress(const std::string& text) {
        Compressed out;
        for (unsigned char c : text) out.f[c]++;
        std::vector<HNode> t;
        int root = buildTree(out.f, t);
        if (root == -1) return out;
        std::vector<std::string> codes(256);
        makeCodes(t, root, "", codes);
        for (unsigned char c : text)
            for (char bit : codes[c]) {
                if (out.bitCount % 8 == 0) out.bytes.push_back(0);
                if (bit == '1') out.bytes.back() |= 1 << (out.bitCount % 8);
                out.bitCount++;
            }
        return out;
    }

    inline std::string decompress(const Compressed& in) {
        std::vector<HNode> t;
        int root = buildTree(in.f, t);
        std::string text;
        int cur = root;
        for (int i = 0; i < in.bitCount; i++) {
            int bit = (in.bytes[i / 8] >> (i % 8)) & 1;
            if (t[cur].left != -1) cur = bit ? t[cur].right : t[cur].left;
            if (t[cur].left == -1) { text += t[cur].ch; cur = root; }
        }
        return text;
    }

}