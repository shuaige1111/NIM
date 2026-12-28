#include "Worker.h"
#include "core/NimLog.h"

NimWorker::NimWorker() : thread_(&NimWorker::Work, this)
{
}

NimWorker::~NimWorker()
{
    Shutdown();
}

void NimWorker::Submit(Task work)
{
    if (!work)
        return;
    {
        std::lock_guard guard(lock_);
        if (stopping_)
            return;
        queue_.push_back(std::move(work));
    }
    ready_.notify_one();
}

// 用条件变量阻塞工作线程，避免无任务时轮询。异常不允许穿过线程入口。
void NimWorker::Work()
{
    for (;;) {
        Task task;
        {
            std::unique_lock guard(lock_);
            ready_.wait(guard, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_)
                return;
            task = std::move(queue_.front());
            queue_.pop_front();
        }
        try {
            task();
        } catch (...) {
            NimLog::Error("worker.task_failed");
        }
    }
}

void NimWorker::Shutdown()
{
    std::deque<Task> discarded;
    {
        std::lock_guard guard(lock_);
        stopping_ = true;
        discarded.swap(queue_);
    }
    ready_.notify_all();
    if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id())
        thread_.join();
}
