#include <duilib/Plugins/WSPluginKit.h>
#include "NimEmbeddedResources.h"
#include <algorithm>
#include <charconv>
#include <cmath>

class WSMyGauge final : public WSPluginContext
{
  public:
    void Set(std::string_view name, std::string_view value) override
    {
        if (name == "value")
        {
            Update(value, false);
        }
        if (name == "color" && (value.size() == 7 || value.size() == 9) && value.front() == '#')
        {
            uint32_t color = 0;
            auto r = std::from_chars(value.data() + 1, value.data() + value.size(), color, 16);
            if (r.ec == std::errc{} && r.ptr == value.data() + value.size())
            {
                color_ = color | (value.size() == 7 ? 0xff000000u : 0u);
            }
        }
    }
    void Draw(const WSCanvasV1& p, WSRectV1 r, uint32_t) override
    {
        const int x = r.x + r.width / 2, y = r.y + r.height * 2 / 3;
        const int radius = std::max(1, std::min(r.width / 2 - 12, r.height / 2 - 5));
        constexpr double pi = 3.141592653589793;
        p.arc(p.context, x, y, radius, pi, pi, p.muted);
        p.arc(p.context, x, y, radius, pi, value_ * pi / 100., color_);
        p.arc(p.context, x, y, std::max(1, radius - 9), 0, 2 * pi, p.surface);
        auto caption = std::to_string(value_) + "%";
        p.text(p.context, {r.x, y - 24, r.width, 30}, String(caption), p.ink, 19, 1);
    }
    bool Input(const WSInputV1& e) override
    {
        int delta = 0;
        if (e.type == WS_PRESS || e.key == WS_KEY_UP || e.key == WS_KEY_RIGHT)
        {
            delta = 1;
        }
        if (e.key == WS_KEY_DOWN || e.key == WS_KEY_LEFT)
        {
            delta = -1;
        }
        if (e.type == WS_WHEEL)
        {
            delta = -e.delta;
        }
        return delta && Update(std::to_string(value_ + delta), true);
    }
    bool Accessible(WSAccessibleV1& a) override
    {
        a.role = String("slider");
        a.name = String("负载");
        a.unit = String("%");
        a.current = value_;
        a.minimum = 0;
        a.maximum = 100;
        a.step = 1;
        return true;
    }
    bool Perform(std::string_view action, std::string_view value) override
    {
        return action == "setValue" && Update(value, true);
    }

  private:
    bool Update(std::string_view input, bool notify)
    {
        if (input.empty())
        {
            return false;
        }
        int value = 0;
        auto r = std::from_chars(input.data(), input.data() + input.size(), value);
        if (r.ec != std::errc{} || r.ptr != input.data() + input.size())
        {
            return false;
        }
        value_ = std::clamp(value, 0, 100);
        if (notify)
        {
            auto text = std::to_string(value_);
            Sync("value", text);
            Emit("commit", text);
        }
        return true;
    }
    int value_ = 62;
    uint32_t color_ = 0xff087d85;
};

// 插件只接触 C 函数表，所有权留在创建它的模块。
extern "C" WS_PLUGIN_EXPORT int32_t NIM_CALL NimPluginInitialize(const WSPluginHostV1* host, WSPluginApiV1* api)
{
    if (!host || !api || api->size < sizeof(*api) || host->size < sizeof(*host) ||
        api->version != NIM_PLUGIN_API || host->version != NIM_PLUGIN_API)
    {
        return 0;
    }
    auto str = WSPluginResource::String;
    static const WSPropertyV1 fields[] = {
        {sizeof(WSPropertyV1),
         str("value"),
         str("当前读数"),
         str("62"),
         str("number"),
         {},
         str("0 到 100"),
         0,
         100,
         1,
         1,
         nullptr,
         nullptr},
        {sizeof(WSPropertyV1),
         str("color"),
         str("仪表颜色"),
         str("#087D85"),
         str("color"),
         {},
         str("色块选色，扩展编辑器在青色和蓝色间切换"),
         0,
         0,
         0,
         0,
         nullptr,
         [](WSStringV1 current, void* context, WSPropertyResultV1 result) -> int32_t
         {
             auto next = WSPluginResource::View(current) == "#087D85" ? "#465FD2" : "#087D85";
             result(context, WSPluginResource::String(next));
             return 1;
         }}};
    static const auto control = [&]
    {
        auto item = WSPluginContext::Control<WSMyGauge>("WSMyGauge", "负载仪表", 230, 156);
        item.category = str("仪器仪表");
        item.events = str("commit");
        item.properties = fields;
        item.propertyCount = 2;
        return item;
    }();
    api->id = str("com.example.instruments");
    api->release = str("1.0.0");
    api->controls = &control;
    api->count = 1;
    api->resource = [](WSStringV1 name, const uint8_t** bytes, uint32_t* count) -> int32_t
    {
        if (!bytes || !count || WSPluginResource::View(name) != "ui.zip")
        {
            return 0;
        }
        *bytes = NimEmbeddedResources::bytes;
        *count = sizeof(NimEmbeddedResources::bytes);
        return 1;
    };
    return 1;
}
