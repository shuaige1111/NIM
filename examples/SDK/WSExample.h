#pragma once
#include <core/NimVersion.h>
#include <duilib/Widgets/WSControls.h>

class WSExample final
{
  public:
    using Lookup = std::function<std::shared_ptr<WSWidget>(const std::wstring&)>;

    bool Bind(const Lookup& find)
    {
        auto panel = find(L"panel");
        auto chart = find(L"chart");
        auto width = find(L"lineWidth");
        if (!panel || !chart || !width)
        {
            return false;
        }

        // 从图表属性读取默认值，初始线宽只需在一处定义。
        auto field = WSMetadata::Property(chart->tag, L"linewidth");
        if (!field)
        {
            return false;
        }
        width->Set(L"value", chart->Get(field->name, field->defaultValue));

        // 在容器上接收步进框的提交事件，更新图表时保留当前数据。
        commit_ = panel->OnEvent(L"commit",
                                 [chart](WSEvent& event)
                                 {
                                     if (event.change && event.source.Get(L"name") == L"lineWidth")
                                     {
                                         WSProperty::Apply(*chart, L"linewidth", event.change->value);
                                     }
                                 });
        return true;
    }

  private:
    WSConnection commit_;
};
