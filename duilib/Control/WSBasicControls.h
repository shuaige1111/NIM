#pragma once
#include "duilib/UIlib.h"
#include "core/NimDateTime.h"
#include <cwchar>

class UILIB_API WSEdit : public ui::RichEdit
{
  public:
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
};

class UILIB_API WSSelect : public ui::Combo
{
  public:
    WSSelect();
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
    void PaintText(ui::IRenderContext* render) override;
    void SetItems(const std::vector<std::wstring>& choices, int selected = 0);
    bool Choose(const std::wstring& text);
    void Select(int index);
    void Append(const std::wstring& value);
    bool Expanded() const
    {
        return m_pWindow != nullptr;
    }

  private:
    std::wstring itemClass_ = L"pickitem";
};

class UILIB_API WSViewport : public ui::ScrollableBox
{
  public:
    WSViewport() : ui::ScrollableBox(new ui::VLayout)
    {
    }
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
    void Reset();
};

class UILIB_API WSDate : public ui::Button
{
  public:
    WSDate();
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
    void Activate() override;
    void PaintText(ui::IRenderContext* render) override;
    void SetDate(const std::wstring& text);
    void SetTime(NimDateTime value);

  private:
    NimDateTime time_{};
    bool clock_ = true;
};

class UILIB_API NimUi
{
  public:
    static NimDateTime LocalTime();
    static int Scale(int pixels);
    static std::wstring Read(ui::Control* item);
    static void Write(ui::Control* item, const std::wstring& value);
    static void Visit(ui::Control* root, const std::function<void(ui::Control*)>& visit);
    static std::string Utf8(const std::wstring& text);
    static bool Copy(HWND owner, const std::wstring& value);
    static void Arrow(ui::IRenderContext* dc, ui::UiRect area);
    static std::wstring Resource(const std::wstring& file);
};

class UILIB_API WSCheck : public ui::CheckBox
{
  public:
    void PaintStatusImage(ui::IRenderContext* dc) override
    {
        auto r = GetPos();
        int y = (r.top + r.bottom) / 2, x = r.left + NimUi::Scale(2), h = NimUi::Scale(7);
        ui::UiRect box(x, y - h, x + 2 * h, y + h);
        dc->DrawColor(box, IsSelected() ? 0xff219b8c : 0xff101d2e);
        dc->DrawRect(box, 1, IsSelected() ? 0xff6adecc : 0xff628098);
        if (IsSelected())
        {
            dc->DrawLine({x + 2, y, x + h - 1, y + h / 2}, 2, 0xffffffff);
            dc->DrawLine({x + h - 1, y + h / 2, x + 2 * h - 2, y - h / 2}, 2, 0xffffffff);
        }
    }
};

class UILIB_API WSRadio : public ui::Option
{
  public:
    void PaintStatusImage(ui::IRenderContext* dc) override
    {
        auto r = GetPos();
        int y = (r.top + r.bottom) / 2, x = r.left + NimUi::Scale(9), h = NimUi::Scale(7);
        dc->DrawEllipse({x - h, y - h, x + h, y + h}, 1, IsSelected() ? 0xff66e7d4 : 0xff6993b2);
        h = NimUi::Scale(4);
        if (IsSelected())
        {
            dc->FillEllipse({x - h, y - h, x + h, y + h}, 0xff66e7d4);
        }
    }
};

// 宽屏保留一排操作，窄屏按布局指定的位置换行，避免把标签和输入框拆开。
class UILIB_API WSToolbar final : public ui::Box
{
  public:
    WSToolbar() : ui::Box(new ui::HLayout)
    {
    }
    void SetAttribute(const std::wstring& name, const std::wstring& value) override
    {
        if (name == L"wrapat")
        {
            wrap_ = static_cast<int>(std::wcstol(value.c_str(), nullptr, 10));
        }
        else
        {
            ui::Box::SetAttribute(name, value);
        }
    }
    ui::CSize EstimateSize(ui::CSize available) override
    {
        return {DUI_LENGTH_STRETCH, GetFixedHeight() * (Wrap(available.cx) ? 2 : 1)};
    }
    void SetPos(ui::UiRect r) override
    {
        if (!Wrap(r.GetWidth()))
        {
            return ui::Box::SetPos(r);
        }
        ui::Control::SetPos(r);
        std::vector<ui::Control*> first, second;
        for (int i = 0; i < GetCount(); ++i)
        {
            (i < wrap_ ? first : second).push_back(GetItemAt(i));
        }
        int middle = r.top + GetFixedHeight();
        GetLayout()->ArrangeChild(first, {r.left, r.top, r.right, middle});
        GetLayout()->ArrangeChild(second, {r.left, middle, r.right, r.bottom});
    }

  private:
    bool Wrap(int width)
    {
        if (wrap_ <= 0 || wrap_ >= GetCount())
        {
            return false;
        }
        int used = 0;
        for (int i = 0; i < GetCount(); ++i)
        {
            auto* item = GetItemAt(i);
            if (!item->IsVisible())
            {
                continue;
            }
            if (used)
            {
                used += GetLayout()->GetChildMargin();
            }
            used += item->GetFixedWidth();
        }
        return used > width;
    }
    int wrap_ = 0;
};
