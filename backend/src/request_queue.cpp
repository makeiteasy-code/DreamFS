#include "request_queue.hpp"
#include <thread>

namespace dreamfs {

CircularRequestQueue::CircularRequestQueue(size_t capacity)
    : buf_(capacity < 4 ? 4 : capacity), cap_(buf_.size()) {}

CircularRequestQueue::~CircularRequestQueue() {
    stop();
}

bool CircularRequestQueue::enqueue(const CommandRequest& req) {
    std::unique_lock<std::mutex> lock(mtx_);
    if (stopped_ || count_ >= cap_) {
        return false; // queue full -> caller returns HTTP 429/503
    }
    buf_[tail_] = req;
    tail_ = (tail_ + 1) % cap_;
    ++count_;
    cv_.notify_one();
    return true;
}

bool CircularRequestQueue::dequeue(CommandRequest& out) {
    std::unique_lock<std::mutex> lock(mtx_);
    cv_.wait(lock, [this]() { return stopped_ || count_ > 0; });
    if (count_ == 0) {
        return false;
    }
    out = buf_[head_];
    buf_[head_] = CommandRequest{}; // release string/callback memory
    head_ = (head_ + 1) % cap_;
    --count_;
    return true;
}

void CircularRequestQueue::stop() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        stopped_ = true;
    }
    cv_.notify_all();
}

size_t CircularRequestQueue::size() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return count_;
}

SingleWorker::SingleWorker(CircularRequestQueue& queue, Handler handler)
    : queue_(queue), handler_(std::move(handler)) {}

SingleWorker::~SingleWorker() {
    stop();
}

void SingleWorker::start() {
    if (running_.exchange(true)) return;
    std::thread(&SingleWorker::run, this).detach();
}

void SingleWorker::stop() {
    if (!running_.exchange(false)) return;
    queue_.stop();
    // Brief pause so detached worker exits cleanly before main tears down
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
}

void SingleWorker::run() {
    CommandRequest req;
    while (running_.load() && queue_.dequeue(req)) {
        std::string result = handler_(req);
        if (req.on_done) {
            req.on_done(result);
        }
    }
}

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Runs the circular queue operations and the worker loop.
 * - enqueue(): Rejects cleanly when full instead of crashing or dropping
 *   pointers, then wakes the worker with notify_one().
 * - dequeue(): Waits until a request arrives, pops from head_, wraps with %,
 *   and clears the slot so std::string buffers don't stay pinned.
 * - SingleWorker::run(): Loops forever while running, calls your handler, and
 *   sends the result back via on_done.
 */