#pragma once
#include "WSModel.h"

// 属性的编辑方式、允许值和更新范围由控件库统一提供。
struct WSPropertyInfo
{
    enum class Update
    {
        Paint,
        Arrange,
        Measure,
        Reload
    };
    std::wstring name, label, defaultValue, description;
    WSItemDelegate editor;
    Update update = Update::Reload;
};

struct WSControlInfo
{
    std::wstring label;
    int width = 200, height = 38;
    std::wstring fields;
    WSWidget::WSProps initial;
    std::wstring tag, category, keywords;
    std::vector<WSPropertyInfo> properties;
    std::vector<std::wstring> events;
    bool container = false;
    bool tabStop = true;
};

class WS_UI_API WSMetadata final
{
  public:
    static const WSControlInfo* Find(const std::wstring& tag);
    static const WSPropertyInfo* Property(const std::wstring& tag, const std::wstring& key);
    static std::wstring Caption(const std::wstring& key);
    static WSItemDelegate Editor(const std::wstring& key, const std::wstring& tag);
    static bool Validate(const std::wstring& tag, const std::wstring& key, const std::wstring& value,
                         std::wstring* reason = nullptr);
    static std::wstring Default(const std::wstring& tag, const std::wstring& key);

  private:
    friend class WSRegistry;
    static void Describe(WSControlInfo& info, const std::wstring& events);
    static WSItemDelegate Rules(const std::wstring& key, const std::wstring& tag);
    static WSPropertyInfo::Update Impact(const std::wstring& tag, const std::wstring& key);
    static std::vector<std::wstring> Split(const std::wstring& input, wchar_t delimiter);
};
