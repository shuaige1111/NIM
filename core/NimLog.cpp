#include "NimLog.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <spdlog/logger.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>

// 独立持有日志实例，不改宿主的默认 logger，也不停止其他模块的日志线程。
class NimLogBackend final
{
  public:
    static spdlog::level::level_enum Severity(NimLog::Level level) noexcept
    {
        switch (level) {
        case NimLog::Level::Debug:
            return spdlog::level::debug;
        case NimLog::Level::Info:
            return spdlog::level::info;
        case NimLog::Level::Warning:
            return spdlog::level::warn;
        default:
            return spdlog::level::err;
        }
    }

    static void Install(spdlog::sink_ptr sink, NimLog::Level level)
    {
        auto logger = std::make_shared<spdlog::logger>("nim", std::move(sink));
        logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v");
        logger->set_level(Severity(level));
        logger->flush_on(spdlog::level::info);
        std::atomic_store(&current, std::move(logger));
    }

    inline static std::shared_ptr<spdlog::logger> current;
};

bool NimLog::Start(const std::filesystem::path& file, Level level) noexcept
{
    try {
        if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
        auto sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(file.native(), 5 * 1024 * 1024, 3);
        NimLogBackend::Install(std::move(sink), level);
        return true;
    } catch (...) {
        try {
            NimLogBackend::Install(std::make_shared<spdlog::sinks::stderr_sink_mt>(), level);
            Warn("log.file_unavailable");
        } catch (...) {
            std::fputs("NIM logging unavailable\n", stderr);
        }
        return false;
    }
}

void NimLog::Write(Level level, std::string_view event) noexcept
{
    try {
        if (auto logger = std::atomic_load(&NimLogBackend::current))
            logger->log(NimLogBackend::Severity(level), spdlog::string_view_t(event.data(), event.size()));
    } catch (...) {
        std::fputs("NIM log write failed\n", stderr);
    }
}

void NimLog::Stop() noexcept
{
    auto logger = std::atomic_exchange(&NimLogBackend::current, std::shared_ptr<spdlog::logger>{});
    try {
        if (logger) logger->flush();
    } catch (...) {
        std::fputs("NIM log flush failed\n", stderr);
    }
}
