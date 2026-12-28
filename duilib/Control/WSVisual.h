#pragma once
#include "duilib/UIlib.h"
#include "core/WSVisualData.h"
#include <variant>

class UILIB_API WSVisual final : public ui::Control
{
  public:
    using Series = WSVisualData::Series;
    using ChartType = WSVisualData::ChartType;
    void Chart(ChartType kind, Series points);
    void QR(const std::wstring& address);
    void Paint(ui::IRenderContext* dc, const ui::UiRect& clip) override;

  private:
    ChartType kind_ = ChartType::Bar;
    std::variant<Series, WSVisualData::QrCode> content_;
};
