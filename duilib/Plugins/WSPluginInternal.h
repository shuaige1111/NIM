#pragma once
#include "NimPlugin.h"
#include "WSPluginManager.h"
#include <mutex>

class WSPluginLoader final
{
  public:
    static std::filesystem::path Directory();
    static void* Open(const std::filesystem::path& file, std::string& error);
    static NimPluginInitializeFn Entry(void* module);
    static void Close(void* module);
    static std::vector<std::filesystem::path> Configured();
};

class WSPluginVersion final
{
  public:
    static bool Compatible(const WSPluginInfo& info);
};

class WSPluginRegistry final
{
  public:
    static const WSPluginHostV1& Host();
    static bool Register(const WSPluginApiV1& api, const WSPluginInfo& info, std::wstring& reason);
    static std::wstring Wide(WSStringV1 value);
    static std::string Utf8(const std::wstring& value);
    static WSStringV1 String(std::string_view value);
};

class WSPluginWidget final : public WSWidget
{
  public:
    explicit WSPluginWidget(const WSControlV1& control);
    ~WSPluginWidget() override;
    bool Valid() const
    {
        return instance_ != nullptr;
    }
    void Send(WSStringV1 action, WSStringV1 value, int index);
    void Sync(WSStringV1 key, WSStringV1 value);
    bool Query(WSAccessibleV1& accessible) const;
    bool Perform(const std::wstring& action, const std::wstring& value);

  private:
    void Load() override;
    void Draw(NimCanvas& canvas) override;
    bool Handle(const WSInput& e) override;
    bool UpdateProperty(const std::wstring& name, const std::wstring& value) override;
    WSControlV1 control_;
    void* instance_ = nullptr;
    bool input_ = false;
};
