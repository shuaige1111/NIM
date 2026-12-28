#pragma once
#include "NimCoreExport.h"
#include <filesystem>
#include <string_view>

class NIM_CORE_API NimLog final
{
  public:
    enum class Level
    {
        Debug,
        Info,
        Warning,
        Error
    };

    // 路径由宿主决定。文件不可写时仍可继续运行，返回 false 提醒宿主。
    static bool Start(const std::filesystem::path& file, Level level = Level::Info) noexcept;
    static void Stop() noexcept;
    static void Debug(std::string_view event) noexcept { Write(Level::Debug, event); }
    static void Info(std::string_view event) noexcept { Write(Level::Info, event); }
    static void Warn(std::string_view event) noexcept { Write(Level::Warning, event); }
    static void Error(std::string_view event) noexcept { Write(Level::Error, event); }

  private:
    NimLog() = delete;
    static void Write(Level level, std::string_view event) noexcept;
};
