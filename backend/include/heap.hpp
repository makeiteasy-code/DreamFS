#pragma once
#include <utility>
#include <vector>

namespace dreamfs {

class MinHeap {
    std::vector<int> a;

public:
    bool isEmpty() {
        return a.empty();
    }

    void push(int value) {
        a.push_back(value);
        int i = a.size() - 1;
        while (i > 0 && a[i] < a[(i - 1) / 2]) {
            std::swap(a[i], a[(i - 1) / 2]);
            i = (i - 1) / 2;
        }
    }

    int pop() {
        int top = a[0];
        a[0] = a.back();
        a.pop_back();

        int i = 0;
        int n = a.size();
        while (2 * i + 1 < n) {
            int child = 2 * i + 1;
            if (child + 1 < n && a[child + 1] < a[child])
                child = child + 1;
            if (a[i] <= a[child]) break;
            std::swap(a[i], a[child]);
            i = child;
        }
        return top;
    }
};

class MaxHeap {
    std::vector<int> a;

public:
    bool isEmpty() {
        return a.empty();
    }

    void push(int value) {
        a.push_back(value);
        int i = a.size() - 1;
        while (i > 0 && a[i] > a[(i - 1) / 2]) {
            std::swap(a[i], a[(i - 1) / 2]);
            i = (i - 1) / 2;
        }
    }

    int pop() {
        int top = a[0];
        a[0] = a.back();
        a.pop_back();

        int i = 0;
        int n = a.size();
        while (2 * i + 1 < n) {
            int child = 2 * i + 1;
            if (child + 1 < n && a[child + 1] > a[child])
                child = child + 1;
            if (a[i] >= a[child]) break;
            std::swap(a[i], a[child]);
            i = child;
        }
        return top;
    }
};

}