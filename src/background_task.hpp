#pragma once

#include <atomic>
#include <functional>
#include <thread>

// Runs a slow calculation on another thread.
// All functions should be called from the same thread.
class background_task
{
  public:
    // The job should return promptly once `stop` is set
    using job = std::function<void(std::atomic<bool> &stop)>;

    background_task() = default;
    ~background_task();
    background_task(const background_task &) = delete;
    background_task &operator=(const background_task &) = delete;

    // Stops the current job, and starts a new one
    void start(job);

    // Stops the current job, and waits for it to finish
    void cancel();

  private:
    std::atomic<bool> m_stop = false;
    std::thread m_thread;
};
