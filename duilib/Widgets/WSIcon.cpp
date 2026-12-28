#include "WSPaint.h"
class WSIconSet final
{
  public:
    static const WSIconSet& Instance()
    {
        static const WSIconSet icons;
        return icons;
    }
    std::map<std::wstring, WSPath> paths;
    std::vector<std::wstring> names;

  private:
    WSIconSet()
    {
        // SVG 轮廓已预先转为十分之一逻辑像素的坐标。255 表示开始下一段。
        static const std::pair<const wchar_t*, const char*> shapes[] = {
#include "third_party/feather/Icons.inl"
        };
        for (auto& entry : shapes)
        {
            auto& path = paths[entry.first];
            names.emplace_back(entry.first);
            auto code = entry.second;
            auto byte = [&]()
            {
                auto hex = [](char c)
                {
                    return c <= '9' ? c - '0' : c - 'a' + 10;
                };
                int value = hex(code[0]) * 16 + hex(code[1]);
                code += 2;
                return value;
            };
            bool first = true;
            while (*code)
            {
                int x = byte();
                if (x == 255)
                {
                    first = true;
                    continue;
                }
                int y = byte();
                if (first)
                {
                    path.Move(x * .1, y * .1);
                }
                else
                {
                    path.Line(x * .1, y * .1);
                }
                first = false;
            }
        }
    }
};
const std::vector<std::wstring>& WSPainter::Icons()
{
    return WSIconSet::Instance().names;
}

bool WSPainter::Icon(NimCanvas& p, NimRect r, const std::wstring& name, uint32_t color, int weight, bool fill)
{
    const auto& shapes = WSIconSet::Instance().paths;
    auto it = shapes.find(name == L"folder-open" ? L"folder" : name);
    if (it == shapes.end() || r.w <= 0 || r.h <= 0)
    {
        return false;
    }
    double size = std::min(r.w, r.h), k = size / 24.;
    WSTransform t{k, 0, 0, k, r.x + (r.w - size) * .5, r.y + (r.h - size) * .5};
    if (fill)
    {
        it->second.Fill(p, color, t);
    }
    it->second.Draw(p, color, weight ? weight : std::max(1, int(std::round(2 * k))), t);
    return true;
}

void WSIcon::Draw(NimCanvas& p)
{
    int n = std::min({bounds_.w, bounds_.h, Integer(L"size", 24)});
    NimRect icon{bounds_.x + (bounds_.w - n) / 2, bounds_.y + (bounds_.h - n) / 2, n, n};
    WSPainter::Icon(p, icon, Get(L"icon", L"star"), Color(Get(L"color"), theme.accent), Integer(L"weight"),
                    Flag(L"filled"));
}
