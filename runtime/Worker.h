#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

// 后台任务按提交顺序运行，退出时取消排队任务并等待正在执行的任务。
class NimWorker final
{
  public:
    using Task = std::function<void()>;
    NimWorker();
    ~NimWorker();
    NimWorker(const NimWorker&) = delete;
    NimWorker& operator=(const NimWorker&) = delete;
    void Submit(Task work);
    void Shutdown();

  private:
    void Work();
    std::mutex lock_;
    std::condition_variable ready_;
    std::deque<Task> queue_;
    bool stopping_ = false;
    std::thread thread_;
};
