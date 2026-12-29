#pragma once
#include "WSMetadata.h"

// 注册发生在窗口创建前。已经发布的类型只追加，保证描述指针在进程内有效。
class WS_UI_API WSRegistry final
{
  public:
    using Factory = std::function<std::shared_ptr<WSWidget>()>;
    using Editor = std::function<bool(std::wstring&)>;
    struct Registration
    {
        WSControlInfo info;
        Factory create;
        std::map<std::wstring, Editor> editors;
    };
    template <class T> static bool Register(const std::wstring& tag, WSControlInfo info)
    {
        info.tag = tag;
        return RegisterBatch({{std::move(info), []()
                               {
                                   return std::make_shared<T>();
                               }}});
    }
    static bool RegisterBatch(std::vector<Registration> controls, const std::wstring& source = {},
                              std::wstring* error = nullptr);
    static bool Reserved(const std::wstring& tag);
    static std::wstring Source(const std::wstring& tag);
    static bool ValidName(const std::wstring& tag);

  private:
    friend class WSMetadata;
    friend class WSPropertyEditorFactory;
    friend class WSWidget;
    class Builtins;
    class Storage;
    static Storage& Current();
    static const Registration* Lookup(const std::wstring& tag);
};

class WS_UI_API WSPropertyEditorFactory final
{
  public:
    using Factory = std::function<WSItemDelegate()>;
    static bool Register(const std::wstring& name, Factory factory);
    static bool Create(const std::wstring& name, WSItemDelegate& editor);
    static WSRegistry::Editor Find(const std::wstring& tag, const std::wstring& key);
};
