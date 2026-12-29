#include "WSPluginInternal.h"
#include "core/NimLog.h"
#include <codecvt>
#include <locale>
#include <sstream>
#include <stdexcept>

std::wstring WSPluginRegistry::Wide(WSStringV1 value)
{
    if (!value.length)
    {
        return {};
    }
    if (!value.data || value.length > 4194304)
    {
        throw std::invalid_argument("invalid plugin string");
    }
#ifdef _WIN32
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> codec;
#else
    std::wstring_convert<std::codecvt_utf8<wchar_t>> codec;
#endif
    return codec.from_bytes(value.data, value.data + value.length);
}

std::string WSPluginRegistry::Utf8(const std::wstring& value)
{
#ifdef _WIN32
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().to_bytes(value);
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(value);
#endif
}

WSStringV1 WSPluginRegistry::String(std::string_view value)
{
    return {value.data(), static_cast<uint32_t>(value.size())};
}

const WSPluginHostV1& WSPluginRegistry::Host()
{
    static const WSPluginHostV1 api = {sizeof(WSPluginHostV1),
                                       NIM_PLUGIN_API,
                                       [](WSStringV1 message)
                                       {
                                           if (message.data && message.length <= 4096)
                                           {
                                               NimLog::Info(std::string_view(message.data, message.length));
                                           }
                                       },
                                       [](void* p)
                                       {
                                           try
                                           {
                                               if (p)
                                               {
                                                   static_cast<WSPluginWidget*>(p)->Refresh();
                                               }
                                           }
                                           catch (...)
                                           {
                                               NimLog::Warn("plugin.refresh.failed");
                                           }
                                       },
                                       [](void* p, WSStringV1 action, WSStringV1 value, int32_t index)
                                       {
                                           try
                                           {
                                               if (p)
                                               {
                                                   static_cast<WSPluginWidget*>(p)->Send(action, value, index);
                                               }
                                           }
                                           catch (...)
                                           {
                                               NimLog::Warn("plugin.event.failed");
                                           }
                                       },
                                       [](void* p, WSStringV1 key, WSStringV1 value)
                                       {
                                           try
                                           {
                                               if (p)
                                               {
                                                   static_cast<WSPluginWidget*>(p)->Sync(key, value);
                                               }
                                           }
                                           catch (...)
                                           {
                                               NimLog::Warn("plugin.sync.failed");
                                           }
                                       }};
    return api;
}

class WSPluginFields final
{
  public:
    static std::vector<std::wstring> List(WSStringV1 input, wchar_t separator)
    {
        std::vector<std::wstring> output;
        std::wistringstream stream(WSPluginRegistry::Wide(input));
        for (std::wstring item; std::getline(stream, item, separator);)
        {
            output.push_back(item);
        }
        return output;
    }

    static bool Describe(const WSPropertyV1& src, WSPropertyInfo& field)
    {
        if (src.size != sizeof(src))
        {
            return false;
        }
        field.name = WSPluginRegistry::Wide(src.key);
        field.label = WSPluginRegistry::Wide(src.label);
        field.description = WSPluginRegistry::Wide(src.description);
        field.defaultValue = WSPluginRegistry::Wide(src.initial);
        field.update = WSPropertyInfo::Update::Paint;
        auto name = WSPluginRegistry::Wide(src.editor);
        auto& editor = field.editor;
        using Kind = WSItemDelegate::Kind;
        if (field.name.empty() || field.name.size() > 128 || field.name == L"name" ||
            field.name.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                std::wstring::npos ||
            (field.name[0] >= L'0' && field.name[0] <= L'9'))
        {
            return false;
        }
        if (name == L"number")
        {
            if (!std::isfinite(src.minimum) || !std::isfinite(src.maximum) || src.maximum < src.minimum ||
                !std::isfinite(src.step) || src.step < 0)
            {
                return false;
            }
            editor.type = Kind::Number;
            editor.minimum = src.minimum;
            editor.maximum = src.maximum;
            editor.step = src.step;
            editor.integral = src.integral != 0;
        }
        else if (name == L"choice")
        {
            editor.type = Kind::Choice;
            editor.choices = List(src.choices, L'|');
            if (editor.choices.empty())
            {
                return false;
            }
        }
        else if (name == L"check")
        {
            editor.type = Kind::Check;
        }
        else if (name == L"color")
        {
            editor.type = Kind::Color;
        }
        else if (name == L"colors")
        {
            editor.type = Kind::ColorList;
        }
        else if (name == L"date")
        {
            editor.type = Kind::Date;
        }
        else if (name == L"readonly")
        {
            editor.type = Kind::ReadOnly;
        }
        else if (!name.empty() && name != L"text" && !WSPropertyEditorFactory::Create(name, editor))
        {
            return false;
        }
        if (src.validate)
        {
            editor.valid = [callback = src.validate](const std::wstring& value)
            {
                try
                {
                    auto bytes = WSPluginRegistry::Utf8(value);
                    return callback(WSPluginRegistry::String(bytes)) == 1;
                }
                catch (...)
                {
                    return false;
                }
            };
        }
        return true;
    }
};

bool WSPluginRegistry::Register(const WSPluginApiV1& api, const WSPluginInfo& info, std::wstring& reason)
{
    if (api.size != sizeof(api) || api.version != NIM_PLUGIN_API || !api.controls ||
        api.count != info.controls.size() || Wide(api.id) != Wide(String(info.id)) ||
        Wide(api.release) != Wide(String(info.version)))
    {
        reason = L"插件接口与清单不一致";
        return false;
    }
    std::vector<WSRegistry::Registration> batch;
    std::set<std::wstring> expected(info.controls.begin(), info.controls.end());
    for (uint32_t i = 0; i < api.count; ++i)
    {
        const auto& c = api.controls[i];
        if (c.size != sizeof(c) || !c.create || !c.destroy || !c.draw || !c.set || c.propertyCount > 256 ||
            (c.propertyCount && !c.properties) || !expected.erase(Wide(c.tag)))
        {
            reason = L"控件声明与清单不符或缺少必要回调";
            return false;
        }
        WSControlInfo descriptor;
        std::map<std::wstring, WSRegistry::Editor> editors;
        descriptor.tag = Wide(c.tag);
        descriptor.label = Wide(c.label);
        descriptor.category = Wide(c.category);
        descriptor.keywords = Wide(c.keywords);
        descriptor.width = c.width;
        descriptor.height = c.height;
        descriptor.events = WSPluginFields::List(c.events, L',');
        descriptor.tabStop = c.tabStop != 0;
        for (uint32_t j = 0; j < c.propertyCount; ++j)
        {
            WSPropertyInfo field;
            if (!WSPluginFields::Describe(c.properties[j], field))
            {
                reason = L"属性编辑器或属性类型无效";
                return false;
            }
            if (auto command = c.properties[j].edit)
            {
                editors[field.name] = [command](std::wstring& value)
                {
                    struct Change
                    {
                        bool received = false;
                        std::wstring value;
                    };
                    Change change;
                    try
                    {
                        auto bytes = WSPluginRegistry::Utf8(value);
                        auto result = command(WSPluginRegistry::String(bytes), &change,
                                              [](void* p, WSStringV1 result)
                                              {
                                                  auto& change = *static_cast<Change*>(p);
                                                  try
                                                  {
                                                      change.value = WSPluginRegistry::Wide(result);
                                                      change.received = true;
                                                  }
                                                  catch (...)
                                                  {
                                                      change.received = false;
                                                  }
                                              });
                        if (result == 1 && change.received)
                        {
                            value = std::move(change.value);
                            return true;
                        }
                    }
                    catch (...)
                    {
                        NimLog::Warn("plugin.editor.failed");
                    }
                    return false;
                };
            }
            descriptor.initial[field.name] = field.defaultValue;
            descriptor.properties.push_back(std::move(field));
        }
        batch.push_back({std::move(descriptor),
                         [control = c]() -> std::shared_ptr<WSWidget>
                         {
                             try
                             {
                                 auto item = std::make_shared<WSPluginWidget>(control);
                                 if (item->Valid())
                                 {
                                     return item;
                                 }
                             }
                             catch (...)
                             {
                                 NimLog::Error("plugin.factory.failed");
                             }
                             return {};
                         },
                         std::move(editors)});
    }
    return WSRegistry::RegisterBatch(std::move(batch), Wide(String(info.id)), &reason);
}
