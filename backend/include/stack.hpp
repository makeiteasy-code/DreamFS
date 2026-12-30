#pragma once
#include <vector>


namespace dreamfs {

        
    template <typename T>
    class Stack {
        std::vector<T> items;
    public:
        void push(const T& value) {
            items.push_back(value);
        }

        bool pop(T& out) {
            if(items.empty()) return 0;
            out = items.back();
            items.pop_back();
            return 1;
        }

        const T* top() const {
            if(items.empty()) return nullptr;
            return &items.back();
        }

        bool isEmpty() const {
            return items.empty();
        }

        int size() const {
            return items.size();
        }
    };
}