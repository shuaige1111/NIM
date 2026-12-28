#pragma once
#include "runtime/Dispatcher.h"
#include <atomic>
#include <unordered_map>

class LinuxPump final : public NimDispatcher::Pump
{
  public:
    LinuxPump();
    void Run(Delegate* delegate) override;
    void Quit() override;
    void ScheduleWork() override;
    void ScheduleDelayedWork(const nbase::TimeTicks& deadline) override;
    void Watch(int fd, NimDispatcher::Task readable) override;
    void Forget(int fd) override;

  private:
    class Descriptor
    {
      public:
        explicit Descriptor(int value);
        ~Descriptor();
        Descriptor(const Descriptor&) = delete;
        Descriptor& operator=(const Descriptor&) = delete;
        const int fd;
    };
    void Add(int fd, uint64_t token);
    static void Drain(int fd);
    Descriptor poll_, wake_, timer_;
    std::atomic<bool> quit_{false};
    struct Watcher {
        int fd;
        NimDispatcher::Task callback;
    };
    std::unordered_map<uint64_t, Watcher> watches_;
    uint64_t sequence_ = 2;
    int64_t deadline_ = 0;
};
