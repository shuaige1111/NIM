#include "LinuxPump.h"
#include <array>
#include <cerrno>
#include <system_error>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

LinuxPump::Descriptor::Descriptor(int value) : fd(value)
{
    if (fd < 0)
        throw std::system_error(errno, std::generic_category(), "UI descriptor");
}

LinuxPump::Descriptor::~Descriptor()
{
    ::close(fd);
}

LinuxPump::LinuxPump()
    : poll_(epoll_create1(EPOLL_CLOEXEC)), wake_(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)),
      timer_(timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK))
{
    Add(wake_.fd, 1);
    Add(timer_.fd, 2);
}

void LinuxPump::Add(int fd, uint64_t token)
{
    epoll_event e{};
    e.data.u64 = token;
    e.events = EPOLLIN;
    if (epoll_ctl(poll_.fd, EPOLL_CTL_ADD, fd, &e) != 0)
        throw std::system_error(errno, std::generic_category(), "epoll_ctl");
}

// 每次注册使用新编号，避免系统复用 fd 后把旧事件送给新窗口。
void LinuxPump::Watch(int fd, NimDispatcher::Task readable)
{
    const auto id = ++sequence_;
    Add(fd, id);
    watches_.emplace(id, Watcher{fd, std::move(readable)});
}

void LinuxPump::Forget(int fd)
{
    for (auto it = watches_.begin(); it != watches_.end(); ++it) {
        if (it->second.fd != fd)
            continue;
        epoll_ctl(poll_.fd, EPOLL_CTL_DEL, fd, nullptr);
        watches_.erase(it);
        return;
    }
}

void LinuxPump::ScheduleWork()
{
    const uint64_t value = 1;
    while (::write(wake_.fd, &value, sizeof(value)) < 0) {
        if (errno == EAGAIN)
            return;
        if (errno != EINTR)
            throw std::system_error(errno, std::generic_category(), "eventfd");
    }
}

void LinuxPump::Drain(int fd)
{
    uint64_t value;
    while (::read(fd, &value, sizeof(value)) < 0 && errno == EINTR) {
    }
}

// 只为最早的任务设一次闹钟，空队列解除定时，不用固定频率刷新。
void LinuxPump::ScheduleDelayedWork(const nbase::TimeTicks& deadline)
{
    const auto due = deadline.ToInternalValue();
    if (due == deadline_)
        return;
    itimerspec spec{};
    if (due) {
        const auto now = std::chrono::duration_cast<std::chrono::microseconds>(
                             NimDispatcher::Clock::now().time_since_epoch())
                             .count();
        const auto us = std::max<int64_t>(1, due - now);
        spec.it_value.tv_sec = us / 1000000;
        spec.it_value.tv_nsec = (us % 1000000) * 1000;
    }
    if (timerfd_settime(timer_.fd, 0, &spec, nullptr) < 0)
        throw std::system_error(errno, std::generic_category(), "timerfd_settime");
    deadline_ = due;
}

void LinuxPump::Quit()
{
    quit_.store(true);
    ScheduleWork();
}

void LinuxPump::Run(Delegate* delegate)
{
    std::array<epoll_event, 16> events{};
    while (!quit_.load()) {
        // 限制单轮任务数量，让键鼠、定时器和重绘都有执行机会。
        int pending = 0;
        while (pending < 32 && !quit_ && delegate->DoWork())
            ++pending;
        nbase::TimeTicks next;
        int timed = 0;
        while (timed < 16 && !quit_ && delegate->DoDelayedWork(&next))
            ++timed;
        if (quit_)
            break;
        ScheduleDelayedWork(next);
        const bool more = delegate->DoIdleWork() || pending == 32 || timed == 16;
        if (quit_)
            break;
        const int count = epoll_wait(poll_.fd, events.data(), events.size(), more ? 0 : -1);
        if (count < 0) {
            if (errno == EINTR)
                continue;
            throw std::system_error(errno, std::generic_category(), "epoll_wait");
        }
        for (int i = 0; i < count && !quit_; ++i) {
            const uint64_t token = events[i].data.u64;
            if (token == 1)
                Drain(wake_.fd);
            else if (token == 2) {
                Drain(timer_.fd);
                deadline_ = 0;
            } else if (auto it = watches_.find(token); it != watches_.end()) {
                auto callback = it->second.callback;
                callback();
            }
        }
    }
}
