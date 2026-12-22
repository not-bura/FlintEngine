#pragma once

#include <atomic>
#include <condition_variable>
#include <future>
#include <mutex>
#include <stop_token>
#include <thread>

namespace FlintStd
{
    using std::async;
    using std::atomic;
    using std::condition_variable_any;
    using std::future;
    using std::future_status;
    using std::jthread;
    using std::launch;
    using std::lock_guard;
    using std::memory_order_relaxed;
    using std::mutex;
    using std::stop_token;
    namespace this_thread
    {
        using std::this_thread::sleep_for;
    }
    using std::unique_lock;
}
