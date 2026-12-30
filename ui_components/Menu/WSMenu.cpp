#include "WSMenuReader.h"
#include "ui_components/WSDesktopPlatform.h"

class WSMenuPage final
{
  public:
    std::vector<WSMenuItem> root;
    std::vector<int> path;
    int selected = 0, first = 0, rows = 0;
    std::wstring choice;
    WSMenu::Result done;
    const std::vector<WSMenuItem>& Items() const
    {
        auto level = &root;
        for (int index : path)
        {
            level = &(*level)[index].children;
        }
        return *level;
    }
    static bool Valid(const std::vector<WSMenuItem>& list, int depth = 0)
    {
        if (list.empty() || list.size() > 4096 || depth > 16)
        {
            return false;
        }
        for (const auto& item : list)
        {
            if (item.separator ? !item.children.empty()
                               : (item.text.empty() ||
                                  (item.children.empty() ? item.id.empty() : !Valid(item.children, depth + 1))))
            {
                return false;
            }
        }
        return true;
    }
    void Step(int delta)
    {
        int n = int(Items().size());
        for (int i = 0; i < n; ++i)
        {
            selected = (selected + n + delta) % n;
            auto& item = Items()[selected];
            if (!item.separator && item.enabled)
            {
                break;
            }
        }
        first = std::clamp(first, selected - rows + 1, selected);
    }
    void Back()
    {
        selected = path.back();
        path.pop_back();
        first = std::max(0, selected - rows + 1);
    }
    bool Input(WSWindow& popup, const WSInput& input)
    {
        using Key = WSInput::Key;
        auto& items = Items();
        if (input.type == WSInput::Type::Wheel)
        {
            Step(input.delta > 0 ? 1 : -1);
            return true;
        }
        if (input.type == WSInput::Type::Move || input.type == WSInput::Type::Release)
        {
            int row = (input.y - 5) / 32;
            if (!path.empty() && row == 0)
            {
                if (input.type == WSInput::Type::Release)
                {
                    Back();
                }
                return true;
            }
            int index = first + row - int(!path.empty());
            if (input.y < 5 || index < 0 || index >= int(items.size()))
            {
                return true;
            }
            selected = index;
        }
        if (input.key == Key::Escape || (input.key == Key::Left && path.empty()))
        {
            popup.Close();
        }
        else if (input.key == Key::Left)
        {
            Back();
        }
        else if (input.key == Key::Up || input.key == Key::Down)
        {
            Step(input.key == Key::Up ? -1 : 1);
        }
        else if (input.type == WSInput::Type::Release || input.key == Key::Enter || input.key == Key::Right)
        {
            auto& item = items[selected];
            if (item.enabled && !item.separator)
            {
                if (!item.children.empty())
                {
                    path.push_back(selected);
                    selected = -1;
                    first = 0;
                    Step(1);
                }
                else if (input.key != Key::Right)
                {
                    choice = item.id;
                    popup.Close();
                }
            }
        }
        return true;
    }
    void Draw(NimCanvas& p, NimRect box) const
    {
        auto t = WSThemeManager::Current();
        p.Fill(box, t.surface);
        p.Stroke(box, t.line);
        auto& items = Items();
        NimRect row{box.x + 5, box.y + 5, box.w - 10, 32};
        if (!path.empty())
        {
            const auto* level = &root;
            const WSMenuItem* parent = nullptr;
            for (int index : path)
            {
                parent = &(*level)[index];
                level = &parent->children;
            }
            WSPainter::Icon(p, {row.x + 7, row.y + 7, 18, 18}, L"chevron-left", t.accent);
            p.Text({row.x + 33, row.y, row.w - 40, 32}, parent->text, t.ink, t.font, 0, true);
            row.y += 32;
        }
        for (int i = first; i < int(items.size()) && row.Bottom() <= box.Bottom(); ++i, row.y += 32)
        {
            const auto& item = items[i];
            if (item.separator)
            {
                p.Fill({row.x + 9, row.y + 16, row.w - 18, 1}, t.line);
                continue;
            }
            if (selected == i && item.enabled)
            {
                WSPainter::RoundRect(p, row, t.radius, t.tint);
            }
            auto ink = item.enabled ? t.ink : t.muted;
            WSPainter::Icon(p, {row.x + 7, row.y + 7, 18, 18}, item.checked ? L"check" : item.icon,
                            item.checked ? t.accent : ink);
            int suffix = item.children.empty() ? p.Width(item.shortcut, t.font - 1) + 12 : 26;
            p.Text({row.x + 34, row.y, std::max(1, row.w - 34 - suffix), 32}, item.text, ink, t.font);
            if (!item.children.empty())
            {
                WSPainter::Icon(p, {row.Right() - 24, row.y + 8, 16, 16}, L"chevron-right", ink);
            }
            else
            {
                p.Text({row.Right() - suffix, row.y, suffix - 6, 32}, item.shortcut, t.muted, t.font - 1, 2);
            }
        }
    }
    static int Height(const std::vector<WSMenuItem>& items, int level = 0)
    {
        int count = int(items.size()) + int(level > 0);
        for (auto& item : items)
        {
            if (!item.children.empty())
            {
                count = std::max(count, Height(item.children, level + 1));
            }
        }
        return count;
    }
};

bool WSMenu::Load(const std::wstring& xml, std::vector<WSMenuItem>& items)
{
    WSMenuReader reader;
    if (xml.empty() || xml.size() > 1024 * 1024 || !reader.Parse(xml) || !reader.Complete() ||
        !WSMenuPage::Valid(reader.root))
    {
        return false;
    }
    items = std::move(reader.root);
    return true;
}

// 快捷键只在绑定对象存活时生效。冲突时让本次新建的命令全部失效。
WSConnection WSMenu::Bind(WSWindow& parent, const std::vector<WSMenuItem>& items, Result command)
{
    if (!parent.IsOpen() || !command || !WSMenuPage::Valid(items))
    {
        return {};
    }
    std::vector<std::shared_ptr<WSCommand>> commands;
    auto bind = [&](auto&& self, const auto& list) -> bool
    {
        for (const auto& item : list)
        {
            if (!item.enabled || item.separator)
            {
                continue;
            }
            if (!item.children.empty())
            {
                if (!self(self, item.children))
                {
                    return false;
                }
            }
            else if (!item.shortcut.empty())
            {
                auto key = std::make_shared<WSCommand>(
                    [id = item.id, command]
                    {
                        command(id);
                    });
                if (!WSShortcutManager::Bind(item.shortcut, key, parent.Handle()))
                {
                    return false;
                }
                commands.push_back(std::move(key));
            }
        }
        return true;
    };
    if (!bind(bind, items))
    {
        return {};
    }
    return WSConnection(
        [commands = std::move(commands)]() mutable
        {
            commands.clear();
        });
}

std::shared_ptr<WSWindow> WSMenu::Show(WSWindow& parent, NimRect anchor, std::vector<WSMenuItem> items,
                                       Result done, int width)
{
    if (!parent.IsOpen() || !WSMenuPage::Valid(items))
    {
        return {};
    }
    auto page = std::make_shared<WSMenuPage>();
    page->root = std::move(items);
    page->done = std::move(done);
    auto screen = parent.Screen();
    auto client = WSDesktopPlatform::Client(parent.Handle());
    auto bounds = screen.pixels;
    width = std::min(std::clamp(width, 166, 960), screen.Logical(bounds.w));
    int count =
        std::min(WSMenuPage::Height(page->root), std::clamp((screen.Logical(bounds.h) - 20) / 32, 2, 20));
    page->rows = std::max(1, count - 1);
    page->selected = -1;
    page->Step(1);
    int height = count * 32 + 10;
    auto x = client.x + screen.Pixel(anchor.x);
    auto y = client.y + screen.Pixel(anchor.Bottom());
    if (y + screen.Pixel(height) > bounds.Bottom())
    {
        y = client.y + screen.Pixel(anchor.y - height);
    }
    x = std::clamp(x, bounds.x, std::max(bounds.x, bounds.Right() - screen.Pixel(width)));
    y = std::clamp(y, bounds.y, std::max(bounds.y, bounds.Bottom() - screen.Pixel(height)));
    auto layout = L"<Window nativeframe=\"false\" shadowattached=\"false\" size=\"" + std::to_wstring(width) +
                  L"," + std::to_wstring(height) + L"\"><VBox><WSRenderView name=\"menu\"/></VBox></Window>";
    return parent.Open(layout, L"Menu",
                       [page, x, y](WSWindow& window)
                       {
                           window.PlacePopup(x, y);
                           WSShadow::Apply(window);
                           auto view = window.Find<WSRenderView>(L"menu");
                           if (!view)
                           {
                               window.Close();
                               return;
                           }
                           view->render = [page](NimCanvas& p, NimRect r)
                           {
                               page->Draw(p, r);
                           };
                           view->input = [page, &window](const WSInput& e)
                           {
                               return page->Input(window, e);
                           };
                           window.Focus(L"menu");
                           window.OnClosed(
                               [page]
                               {
                                   if (page->done)
                                   {
                                       page->done(page->choice);
                                   }
                               });
                       });
}
