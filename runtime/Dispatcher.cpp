#include "Dispatcher.h"
#include <stdexcept>

NimDispatcher::NimDispatcher(std::unique_ptr<Pump> pump) : pump_(std::move(pump))
{
    if (!pump_)
        throw std::invalid_argument("Missing UI message pump");
}

NimDispatcher::~NimDispatcher() = default;

void NimDispatcher::Run()
{
    if (!IsUiThread())
        throw std::logic_error("Run must be called from UI thread");
    pump_->Run(this);
}

void NimDispatcher::Stop()
{
    {
        std::lock_guard guard(lock_);
        stopping_ = true;
    }
    pump_->Quit();
}

void NimDispatcher::Watch(int fd, Task callback)
{
    pump_->Watch(fd, std::move(callback));
}

void NimDispatcher::Forget(int fd)
{
    pump_->Forget(fd);
}

void NimDispatcher::SetFrame(std::function<bool()> frame)
{
    frame_ = std::move(frame);
}

void NimDispatcher::Post(Task task)
{
    if (!task)
        return;
    {
        std::lock_guard guard(lock_);
        if (stopping_)
            return;
        queue_.push_back(std::move(task));
    }
    pump_->ScheduleWork();
}

void NimDispatcher::After(std::chrono::milliseconds delay, Task task)
{
    if (!task)
        return;
    const auto due = Clock::now() + delay;
    bool first;
    {
        std::lock_guard guard(lock_);
        if (stopping_)
            return;
        first = timers_.empty() || due < timers_.begin()->first;
        timers_.emplace(due, std::move(task));
    }
    if (first)
        pump_->ScheduleWork();
}

// 锁只保护队列。释放锁后再调用用户代码，回调可以继续投递任务。
bool NimDispatcher::DoWork()
{
    Task work;
    {
        std::lock_guard guard(lock_);
        if (stopping_ || queue_.empty())
            return false;
        work = std::move(queue_.front());
        queue_.pop_front();
    }
    work();
    return true;
}

bool NimDispatcher::DoDelayedWork(nbase::TimeTicks* next)
{
    Task work;
    {
        std::lock_guard guard(lock_);
        if (stopping_ || timers_.empty())
            return false;
        const auto it = timers_.begin();
        if (it->first > Clock::now()) {
            *next = nbase::TimeTicks(
                std::chrono::duration_cast<std::chrono::microseconds>(it->first.time_since_epoch()).count());
            return false;
        }
        work = std::move(it->second);
        timers_.erase(it);
    }
    work();
    return true;
}

bool NimDispatcher::DoIdleWork()
{
    return frame_ && frame_();
}
