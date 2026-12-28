#pragma once
#include "base/framework/message_pump.h"
#include "base/time/time.h"
#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

// 一个 UI 线程只持有一个调度器，窗口事件和定时任务共用它。
class NimDispatcher final : private nbase::MessagePump::Delegate
{
  public:
    using Task = std::function<void()>;
    using Clock = std::chrono::steady_clock;
    class Pump : public nbase::MessagePump
    {
      public:
        virtual void Watch(int fd, Task readable) = 0;
        virtual void Forget(int fd) = 0;
    };
    explicit NimDispatcher(std::unique_ptr<Pump> pump);
    ~NimDispatcher() override;
    void Run();
    void Stop();
    void Post(Task task);
    void After(std::chrono::milliseconds delay, Task task);
    void Watch(int fd, Task readable);
    void Forget(int fd);
    void SetFrame(std::function<bool()> frame);
    bool IsUiThread() const { return owner_ == std::this_thread::get_id(); }

  private:
    bool DoWork() override;
    bool DoDelayedWork(nbase::TimeTicks* next) override;
    bool DoIdleWork() override;
    std::thread::id owner_ = std::this_thread::get_id();
    std::unique_ptr<Pump> pump_;
    std::mutex lock_;
    std::deque<Task> queue_;
    std::multimap<Clock::time_point, Task> timers_;
    std::function<bool()> frame_;
    bool stopping_ = false;
};
