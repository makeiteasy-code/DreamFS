#pragma once
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace dreamfs {

struct CommandRequest {
    uint32_t user_id = 0;
    std::string token;
    std::string command;
    std::string payload;
    // Callback lets the HTTP layer wait for this specific command's result
    std::function<void(const std::string& result)> on_done;
};

class CircularRequestQueue {
public:
    explicit CircularRequestQueue(size_t capacity = 256);
    ~CircularRequestQueue();

    bool enqueue(const CommandRequest& req);
    bool dequeue(CommandRequest& out); // blocks until item or stop()
    void stop();

    size_t size() const;
    size_t capacity() const { return cap_; }

private:
    std::vector<CommandRequest> buf_;
    size_t cap_;
    size_t head_ = 0;   // next slot to pop
    size_t tail_ = 0;   // next slot to push
    size_t count_ = 0;
    bool stopped_ = false;

    mutable std::mutex mtx_;
    std::condition_variable cv_;
};

class SingleWorker {
public:
    using Handler = std::function<std::string(const CommandRequest&)>;

    SingleWorker(CircularRequestQueue& queue, Handler handler);
    ~SingleWorker();

    void start();
    void stop();

private:
    CircularRequestQueue& queue_;
    Handler handler_;
    std::atomic<bool> running_{false};
    void run();
};

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Implements our bounded circular queue (#3) and the single
 *   worker thread that drains it one command at a time.
 * - head_ and tail_: Two indexes moving around a fixed-size vector using % cap_.
 *   Example: capacity 4 -> 0, 1, 2, 3, then back to 0.
 * - mutex + condition_variable: Lets many users push requests safely while
 *   the worker sleeps instead of burning 100% CPU when idle.
 * - SingleWorker: Only ONE thread touches the data structures and binary
 *   files, which prevents race conditions and file corruption.
 */