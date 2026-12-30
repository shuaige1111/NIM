#include "duilib/Platform/WSFileDialog.h"
#include "duilib/Portable/Resources.h"
#include <glib.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

// 选择窗口是本控件启动的子进程。宿主提前销毁时只关闭自己持有的那一个。
WSFileDialog::~WSFileDialog()
{
    Cancel();
}

void WSFileDialog::Cancel()
{
    state_ = State::Cancelled;
    CloseOutput();
    if (child_ <= 0)
    {
        return;
    }
    int status = 0;
    if (::waitpid(child_, &status, WNOHANG) == 0)
    {
        ::kill(child_, SIGTERM);
        while (::waitpid(child_, &status, 0) < 0 && errno == EINTR)
        {
        }
    }
    g_spawn_close_pid(child_);
    child_ = 0;
}

void WSFileDialog::CloseOutput()
{
    if (output_ >= 0)
    {
        ::close(output_);
    }
    output_ = -1;
}

// 参数逐项传给桌面选择窗口，路径中的空格和引号不交给 shell 解释。
void WSFileDialog::Show(const WSRequest& request)
{
    if (state_ == State::Pending)
    {
        return;
    }
    state_ = State::Failed;
    paths_.clear();
    bytes_.clear();
    path_.clear();
    multiple_ = request.multiple && !request.save;
    std::vector<std::string> args{"zenity", "--file-selection", "--modal",
                                  "--title=" + NimResources::Utf8(request.title)};
    if (multiple_)
    {
        args.emplace_back("--multiple");
        args.emplace_back("--separator=\x1f");
    }
    if (request.owner)
    {
        args.push_back("--attach=" + std::to_string(request.owner));
    }
    if (request.save)
    {
        args.emplace_back("--save");
        args.emplace_back("--confirm-overwrite");
    }
    if (!request.directory.empty() || !request.fileName.empty() || request.save)
    {
        auto folder = NimResources::Utf8(request.directory);
        if (!folder.empty() && folder.back() != '/')
        {
            folder += '/';
        }
        if (!request.fileName.empty())
        {
            folder += NimResources::Utf8(request.fileName);
        }
        else if (request.save && !request.extensions.empty())
        {
            folder += "layout" + NimResources::Utf8(request.extensions.front());
        }
        args.push_back("--filename=" + folder);
    }
    if (request.folder)
    {
        args.emplace_back("--directory");
    }
    else if (!request.extensions.empty())
    {
        std::string filter = "--file-filter=支持的文件 |";
        for (const auto& ext : request.extensions)
        {
            const auto suffix = NimResources::Utf8(ext);
            filter += " *" + suffix;
            auto upper = suffix;
            for (auto& c : upper)
            {
                c = g_ascii_toupper(c);
            }
            if (upper != suffix)
            {
                filter += " *" + upper;
            }
        }
        args.push_back(std::move(filter));
    }
    std::vector<gchar*> argv;
    for (auto& arg : args)
    {
        argv.push_back(arg.data());
    }
    argv.push_back(nullptr);

    auto** env = g_get_environ();
    if (request.owner)
    {
        env = g_environ_setenv(env, "GDK_BACKEND", "x11", TRUE);
    }
    const auto flags = GSpawnFlags(G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_CLOEXEC_PIPES);
    const bool started = g_spawn_async_with_pipes(nullptr, argv.data(), env, flags, nullptr, nullptr, &child_,
                                                  nullptr, &output_, nullptr, nullptr);
    g_strfreev(env);
    if (!started)
    {
        return;
    }
    const int mode = ::fcntl(output_, F_GETFL);
    if (mode < 0 || ::fcntl(output_, F_SETFL, mode | O_NONBLOCK) < 0)
    {
        return;
    }
    state_ = State::Pending;
}

void WSFileDialog::ReadOutput()
{
    char buffer[4096];
    while (output_ >= 0)
    {
        const auto count = ::read(output_, buffer, sizeof(buffer));
        if (count > 0)
        {
            bytes_.append(buffer, size_t(count));
            continue;
        }
        if (count < 0 && errno == EINTR)
        {
            continue;
        }
        if (!count || (errno != EAGAIN && errno != EWOULDBLOCK))
        {
            CloseOutput();
        }
        break;
    }
}

// 借用控件的定时回调收取结果。对话框打开时主窗口仍能处理绘制和关闭消息。
WSFileDialog::State WSFileDialog::Poll()
{
    if (state_ != State::Pending)
    {
        return state_;
    }
    ReadOutput();
    int status = 0;
    const auto done = ::waitpid(child_, &status, WNOHANG);
    if (done == 0 || (done < 0 && errno == EINTR))
    {
        return State::Pending;
    }
    g_spawn_close_pid(child_);
    child_ = 0;
    ReadOutput();
    CloseOutput();
    state_ = State::Failed;
    if (done < 0 || !WIFEXITED(status))
    {
        return state_;
    }
    if (WEXITSTATUS(status) == 1)
    {
        state_ = State::Cancelled;
    }
    else if (WEXITSTATUS(status) == 0)
    {
        if (!bytes_.empty() && bytes_.back() == '\n')
        {
            bytes_.pop_back();
        }
        if (!bytes_.empty())
        {
            size_t start = 0;
            while (start < bytes_.size())
            {
                auto end = multiple_ ? bytes_.find('\x1f', start) : std::string::npos;
                paths_.push_back(NimResources::Wide(bytes_.substr(start, end - start)));
                if (end == std::string::npos)
                {
                    break;
                }
                start = end + 1;
            }
            path_ = paths_.front();
            state_ = State::Selected;
        }
    }
    return state_;
}
