#include "WSPluginInternal.h"
#include "core/NimLog.h"

WSPluginWidget::WSPluginWidget(const WSControlV1& control)
    : WSWidget(WSPluginRegistry::Wide(control.tag)), control_(control)
{
    instance_ = control_.create(&WSPluginRegistry::Host(), this);
}

WSPluginWidget::~WSPluginWidget()
{
    if (instance_)
    {
        try
        {
            control_.destroy(instance_);
        }
        catch (...)
        {
            NimLog::Warn("plugin.destroy.failed");
        }
    }
}

void WSPluginWidget::Load()
{
    auto values = props_;
    if (auto* info = WSMetadata::Find(tag))
    {
        for (const auto& entry : info->initial)
        {
            values.emplace(entry);
        }
    }
    for (auto& pair : values)
    {
        UpdateProperty(pair.first, pair.second);
    }
}

bool WSPluginWidget::UpdateProperty(const std::wstring& name, const std::wstring& value)
{
    try
    {
        auto k = WSPluginRegistry::Utf8(name), v = WSPluginRegistry::Utf8(value);
        control_.set(instance_, WSPluginRegistry::String(k), WSPluginRegistry::String(v));
    }
    catch (...)
    {
        NimLog::Warn("plugin.set.failed");
    }
    return true;
}

void WSPluginWidget::Sync(WSStringV1 key, WSStringV1 value)
{
    auto field = WSPluginRegistry::Wide(key), content = WSPluginRegistry::Wide(value);
    auto* info = WSMetadata::Find(tag);
    if (info && info->initial.count(field) && WSMetadata::Validate(tag, field, content))
    {
        props_[field] = content;
        if (field == L"text")
        {
            text = content;
        }
        InvalidatePaint(bounds_);
    }
}

void WSPluginWidget::Send(WSStringV1 action, WSStringV1 value, int index)
{
    auto name = WSPluginRegistry::Wide(action);
    const auto* info = WSMetadata::Find(tag);
    if (!info || std::find(info->events.begin(), info->events.end(), name) == info->events.end())
    {
        return;
    }
    if (input_)
    {
        Emit(name, index, WSPluginRegistry::Wide(value));
    }
    else
    {
        Publish({name, index, -1, WSPluginRegistry::Wide(value)});
    }
}

// 仅在绘制回调内借用当前画布。插件不接触 Skia、原生句柄或宿主的 C++ 对象。
void WSPluginWidget::Draw(NimCanvas& canvas)
{
    const WSCanvasV1 api{
        sizeof(WSCanvasV1),
        NIM_PLUGIN_API,
        &canvas,
        [](void* ctx, WSRectV1 r, uint32_t color)
        {
            try
            {
                static_cast<NimCanvas*>(ctx)->Fill({r.x, r.y, r.width, r.height}, color);
            }
            catch (...)
            {
            }
        },
        [](void* ctx, int32_t x, int32_t y, int32_t u, int32_t v, uint32_t color, int32_t w)
        {
            try
            {
                static_cast<NimCanvas*>(ctx)->Line(x, y, u, v, color, w);
            }
            catch (...)
            {
            }
        },
        [](void* ctx, WSRectV1 r, WSStringV1 label, uint32_t color, int32_t size, int32_t align)
        {
            try
            {
                static_cast<NimCanvas*>(ctx)->Text({r.x, r.y, r.width, r.height}, WSPluginRegistry::Wide(label),
                                                   color, size, align);
            }
            catch (...)
            {
            }
        },
        [](void* ctx, int32_t x, int32_t y, int32_t r, double from, double span, uint32_t color)
        {
            try
            {
                static_cast<NimCanvas*>(ctx)->Arc(x, y, r, from, span, color);
            }
            catch (...)
            {
            }
        },
        [](void* ctx, WSRectV1 r, const uint32_t* bytes, int32_t w, int32_t h)
        {
            try
            {
                if (bytes && w > 0 && h > 0)
                {
                    static_cast<NimCanvas*>(ctx)->Pixels({r.x, r.y, r.width, r.height}, bytes, w, h);
                }
            }
            catch (...)
            {
            }
        },
        theme.surface,
        theme.ink,
        theme.accent,
        theme.muted,
        theme.font,
        scale};
    try
    {
        control_.draw(instance_, &api, {bounds_.x, bounds_.y, bounds_.w, bounds_.h},
                      (hot_ ? 1u : 0u) | (focused_ ? 2u : 0u) | (enabled_ ? 4u : 0u));
    }
    catch (...)
    {
        NimLog::Error("plugin.paint.failed");
    }
}

bool WSPluginWidget::Handle(const WSInput& e)
{
    if (!control_.input)
    {
        return false;
    }
    auto text = WSPluginRegistry::Utf8(e.text);
    WSInputV1 input{sizeof(WSInputV1),
                    NIM_PLUGIN_API,
                    uint32_t(e.type),
                    uint32_t(e.key),
                    e.x,
                    e.y,
                    e.delta,
                    uint32_t(e.shift),
                    uint32_t(e.ctrl),
                    WSPluginRegistry::String(text)};
    bool result = false;
    input_ = true;
    try
    {
        result = control_.input(instance_, &input) != 0;
    }
    catch (...)
    {
        NimLog::Error("plugin.input.failed");
    }
    input_ = false;
    return result;
}

bool WSPluginWidget::Query(WSAccessibleV1& a) const
{
    a = {};
    a.size = sizeof(a);
    a.version = NIM_PLUGIN_API;
    try
    {
        return control_.accessible && control_.accessible(instance_, &a) == 1 && a.size == sizeof(a) &&
               a.version == NIM_PLUGIN_API;
    }
    catch (...)
    {
        return false;
    }
}

bool WSPluginWidget::Perform(const std::wstring& action, const std::wstring& value)
{
    try
    {
        auto a = WSPluginRegistry::Utf8(action), v = WSPluginRegistry::Utf8(value);
        return control_.perform &&
               control_.perform(instance_, WSPluginRegistry::String(a), WSPluginRegistry::String(v)) == 1;
    }
    catch (...)
    {
        return false;
    }
}
