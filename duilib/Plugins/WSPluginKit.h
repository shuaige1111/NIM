#pragma once
#include "NimPlugin.h"
#include <string>
#include <string_view>
#include <exception>

class WSPluginResource
{
  public:
    static WSStringV1 String(std::string_view value)
    {
        return {value.data(), static_cast<uint32_t>(value.size())};
    }
    static std::string_view View(WSStringV1 value)
    {
        return {value.data ? value.data : "", value.data ? value.length : 0};
    }
};

// C++ 封装只编译进插件。跨 DLL 的回调只使用 NimPlugin.h 的数据类型。
class WSPluginContext : public WSPluginResource
{
  public:
    void Refresh() const
    {
        host_->refresh(instance_);
    }
    void Emit(std::string_view action, std::string_view value = {}, int32_t index = -1) const
    {
        host_->emit(instance_, String(action), String(value), index);
    }
    void Sync(std::string_view key, std::string_view value) const
    {
        host_->sync(instance_, String(key), String(value));
    }
    void Log(std::string_view message) const
    {
        host_->log(String(message));
    }
    virtual ~WSPluginContext() = default;
    virtual void Set(std::string_view, std::string_view)
    {
    }
    virtual void Draw(const WSCanvasV1&, WSRectV1, uint32_t) = 0;
    virtual bool Input(const WSInputV1&)
    {
        return false;
    }
    virtual bool Accessible(WSAccessibleV1&)
    {
        return false;
    }
    virtual bool Perform(std::string_view, std::string_view)
    {
        return false;
    }
    template <class T>
    static WSControlV1 Control(std::string_view tag, std::string_view label, int width, int height)
    {
        WSControlV1 api{};
        api.size = sizeof(api);
        api.tag = String(tag);
        api.label = String(label);
        api.width = width;
        api.height = height;
        api.tabStop = 1;
        api.create = [](const WSPluginHostV1* host, void* owner) -> void*
        {
            try
            {
                if (!host || host->version != NIM_PLUGIN_API || host->size < sizeof(*host))
                {
                    return nullptr;
                }
                WSPluginContext* item = new T;
                item->host_ = host;
                item->instance_ = owner;
                return item;
            }
            catch (...)
            {
                return nullptr;
            }
        };
        api.destroy = [](void* ptr)
        {
            delete static_cast<WSPluginContext*>(ptr);
        };
        api.set = [](void* p, WSStringV1 k, WSStringV1 v)
        {
            try
            {
                static_cast<WSPluginContext*>(p)->Set(View(k), View(v));
            }
            catch (...)
            {
                static_cast<WSPluginContext*>(p)->Log("plugin.set.failed");
            }
        };
        api.draw = [](void* p, const WSCanvasV1* canvas, WSRectV1 rect, uint32_t flags)
        {
            try
            {
                static_cast<WSPluginContext*>(p)->Draw(*canvas, rect, flags);
            }
            catch (...)
            {
                static_cast<WSPluginContext*>(p)->Log("plugin.draw.failed");
            }
        };
        api.input = [](void* p, const WSInputV1* event) -> int32_t
        {
            try
            {
                return static_cast<WSPluginContext*>(p)->Input(*event);
            }
            catch (...)
            {
                return 0;
            }
        };
        api.accessible = [](void* p, WSAccessibleV1* info) -> int32_t
        {
            try
            {
                return static_cast<WSPluginContext*>(p)->Accessible(*info);
            }
            catch (...)
            {
                return 0;
            }
        };
        api.perform = [](void* p, WSStringV1 action, WSStringV1 value) -> int32_t
        {
            try
            {
                return static_cast<WSPluginContext*>(p)->Perform(View(action), View(value));
            }
            catch (...)
            {
                return 0;
            }
        };
        return api;
    }

  private:
    const WSPluginHostV1* host_ = nullptr;
    void* instance_ = nullptr;
};
