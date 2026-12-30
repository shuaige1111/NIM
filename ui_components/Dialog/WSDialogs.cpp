#include "ui_components/WSDesktopPlatform.h"
#include <stdexcept>
#include <cwchar>

class WSDialogState final
{
  public:
    struct Session
    {
        int result = -1;
        bool finished = false;
        WSDialogs::Result done;
        std::vector<WSConnection> connections;
    };
    struct FileRequest
    {
        WSFileDialog dialog;
        WSFileDialog::WSRequest request;
        std::function<void(WSFileDialog::State, std::vector<std::wstring>)> done;
    };
    std::map<WSWindow*, std::shared_ptr<Session>> sessions;
    std::map<uintptr_t, std::shared_ptr<FileRequest>> files;
    WSDialogs::Translate translate;
    static WSDialogState& Current()
    {
        thread_local WSDialogState state;
        return state;
    }
    static std::wstring Text(const std::wstring& key)
    {
        auto lookup = Current().translate;
        return lookup && !key.empty() && key.front() == L'@' ? lookup(key.substr(1)) : key;
    }
    static void Poll(const std::shared_ptr<FileRequest>& request, bool start)
    {
        auto& files = Current().files;
        auto handle = request->request.owner;
        auto it = files.find(handle);
        if (it == files.end() || it->second != request)
        {
            return;
        }
        if (start)
        {
            request->dialog.Show(request->request);
        }
        auto result = request->dialog.Poll();
        auto owner = WSWindow::FromHandle(handle);
        if (!owner || files.find(handle) == files.end() || files.at(handle) != request)
        {
            return;
        }
        if (result == WSFileDialog::State::Pending)
        {
            if (owner->Dispatcher().After(std::chrono::milliseconds(40),
                                          [weak = std::weak_ptr<FileRequest>(request)]
                                          {
                                              if (auto pending = weak.lock())
                                              {
                                                  Poll(pending, false);
                                              }
                                          }))
            {
                return;
            }
            result = WSFileDialog::State::Failed;
        }
        files.erase(handle);
        request->done(result, request->dialog.Results());
    }
    static bool Present(WSActionButton& button, const std::vector<std::wstring>& items,
                        WSOverlay::Result result)
    {
        auto owner = WSWindow::FromHandle(button.window);
        if (!owner || button.Get(L"presentation") == L"inline")
        {
            return false;
        }
        auto report = [items, result](int index)
        {
            result(index, index >= 0 && index < int(items.size()) ? items[index] : L"");
        };
        if (button.tag == L"WSDialog" && !button.Get(L"layoutfile").empty())
        {
            return bool(WSDialogs::Open(*owner, button.Get(L"layoutfile"), Text(button.Get(L"title")),
                                        button.Get(L"modal") != L"false", {}, report));
        }
        auto value = std::wcstol(button.Get(L"popupwidth").c_str(), nullptr, 10);
        if (button.tag == L"WSMessageBox" || button.tag == L"WSDialog")
        {
            WSMessageOptions options;
            options.title = button.Get(L"title", button.text);
            options.content = button.Get(L"content", button.text);
            options.buttons = items;
            options.width = value > 0 ? int(std::min(value, 960L)) : 440;
            auto kind = button.Get(L"kind");
            options.kind = kind == L"error"      ? WSMessageKind::Error
                           : kind == L"warning"  ? WSMessageKind::Warning
                           : kind == L"question" ? WSMessageKind::Question
                                                 : WSMessageKind::Info;
            return bool(WSDialogs::Message(*owner, options, report));
        }
        if (button.tag != L"WSPopup" && button.tag != L"WSMenuBar" && button.tag != L"WSSplitButton")
        {
            return false;
        }
        std::vector<WSMenuItem> menu;
        for (const auto& label : items)
        {
            menu.push_back({std::to_wstring(menu.size()), Text(label)});
        }
        auto anchor = button.Bounds();
        if (button.tag == L"WSMenuBar" && !button.items.empty())
        {
            anchor.w /= int(button.items.size());
            anchor.x += button.selected * anchor.w;
        }
        return bool(WSMenu::Show(
            *owner, anchor, std::move(menu),
            [report](const std::wstring& id)
            {
                report(id.empty() ? -1 : int(std::wcstol(id.c_str(), nullptr, 10)));
            },
            value > 0 ? int(std::min(value, 960L)) : 246));
    }
};

void WSDialogs::Install(Translate translate)
{
    WSDialogState::Current().translate = std::move(translate);
    WSActionButton::SetPresenter(WSDialogState::Present);
}

std::shared_ptr<WSWindow> WSDialogs::Open(WSWindow& parent, const std::wstring& layout,
                                          const std::wstring& title, bool modal, WSWindow::Ready ready,
                                          Result done)
{
    auto session = std::make_shared<WSDialogState::Session>();
    session->done = std::move(done);
    return parent.Open(
        layout, title,
        [session, ready](WSWindow& child)
        {
            WSDialogState::Current().sessions[&child] = session;
            child.OnClosed(
                [key = &child, session]
                {
                    auto& sessions = WSDialogState::Current().sessions;
                    sessions.erase(key);
                    session->connections.clear();
                    if (session->done)
                    {
                        session->done(session->result);
                    }
                });
            for (const auto& item : {std::make_pair(L"accept", 0), std::make_pair(L"cancel", -1)})
            {
                if (auto widget = child.Find(item.first))
                {
                    session->connections.push_back(widget->OnEvent(L"command",
                                                                   [&child, result = item.second](WSEvent&)
                                                                   {
                                                                       Finish(child, result);
                                                                   }));
                }
            }
            if (ready)
            {
                ready(child);
            }
        },
        modal);
}

// 所有关闭方式都经窗口销毁回调交付结果，确保先恢复父窗口输入。
void WSDialogs::Finish(WSWindow& window, int result)
{
    auto& sessions = WSDialogState::Current().sessions;
    auto it = sessions.find(&window);
    if (it != sessions.end() && !it->second->finished && window.IsOpen())
    {
        it->second->finished = true;
        it->second->result = result;
        window.Close();
    }
}

void WSDialogs::CancelAll()
{
    auto& state = WSDialogState::Current();
    auto copy = state.sessions;
    for (auto& session : copy)
    {
        Finish(*session.first, -1);
    }
    auto files = std::move(state.files);
    state.files.clear();
    for (auto& request : files)
    {
        request.second->dialog.Cancel();
        request.second->done(WSFileDialog::State::Cancelled, {});
    }
}

bool WSDialogs::Files(WSWindow& parent, WSFileDialog::WSRequest options,
                      std::function<void(WSFileDialog::State, std::vector<std::wstring>)> done)
{
    auto& files = WSDialogState::Current().files;
    auto handle = parent.Handle();
    if (!handle || !done || files.count(handle) || (options.save && (options.multiple || options.folder)))
    {
        return false;
    }
    auto request = std::make_shared<WSDialogState::FileRequest>();
    options.owner = handle;
    request->request = std::move(options);
    request->done = std::move(done);
    files[handle] = request;
    parent.OnClosed(
        [handle, weak = std::weak_ptr<WSDialogState::FileRequest>(request)]
        {
            if (auto pending = weak.lock())
            {
                auto& files = WSDialogState::Current().files;
                if (files.count(handle) && files.at(handle) == pending)
                {
                    files.erase(handle);
                    pending->dialog.Cancel();
                }
            }
        });
    if (!parent.Post(
            [request](WSWindow&)
            {
                WSDialogState::Poll(request, true);
            }))
    {
        files.erase(handle);
        return false;
    }
    return true;
}

std::shared_ptr<WSWindow> WSDialogs::Message(WSWindow& parent, WSMessageOptions options, Result done)
{
    options.title = WSDialogState::Text(options.title);
    options.content = WSDialogState::Text(options.content);
    if (options.buttons.empty())
    {
        options.buttons.push_back(L"确定");
        if (options.kind == WSMessageKind::Question)
        {
            options.buttons.push_back(L"取消");
        }
    }
    if (options.buttons.size() > 8)
    {
        return {};
    }
    const int count = int(options.buttons.size());
    const int width = std::max(std::clamp(options.width, 300, 960), 40 + count * 90);
    const int initial = std::clamp(options.defaultButton, 0, count - 1);
    // 只拼接数字和固定标签。正文和按钮文字在创建后传入，特殊字符无需 XML 转义。
    std::wstring xml = L"<Window size=\"" + std::to_wstring(width) +
                       L",234\" caption=\"0,0,0,42\" nativeframe=\"false\" shadowattached=\"false\">"
                       L"<VBox><WSRenderView name=\"body\"/><HBox height=\"62\" padding=\"18,10,18,14\" "
                       L"childmargin=\"8\"><Box/>";
    for (int i = 0; i < count; ++i)
    {
        xml += L"<WSButton name=\"choice" + std::to_wstring(i) + L"\" width=\"86\"/>";
    }
    xml += L"</HBox></VBox></Window>";
    return Open(
        parent, xml, options.title, true,
        [=](WSWindow& child)
        {
            WSShadow::Apply(child);
            auto session = WSDialogState::Current().sessions.at(&child);
            auto body = child.Find<WSRenderView>(L"body");
            if (!body)
            {
                throw std::runtime_error("Missing message view");
            }
            auto scroll = std::make_shared<std::pair<int, int>>(0, 0);
            body->overlay = [options, scroll](NimCanvas& canvas, NimRect area)
            {
                auto t = WSThemeManager::Current();
                auto kind = options.kind;
                const auto icon = kind == WSMessageKind::Question  ? L"help-circle"
                                  : kind == WSMessageKind::Error   ? L"x-circle"
                                  : kind == WSMessageKind::Warning ? L"alert-triangle"
                                                                   : L"info";
                auto color = kind == WSMessageKind::Error     ? t.error
                             : kind == WSMessageKind::Warning ? t.warning
                                                              : t.accent;
                canvas.Fill(area, t.surface);
                WSPainter::Icon(canvas, {area.x + 22, area.y + 20, 24, 24}, icon, color, 2);
                canvas.Text({area.x + 58, area.y + 12, area.w - 85, 40}, options.title, t.ink, t.font + 4, 0,
                            true);
                NimRect text{area.x + 24, area.y + 62, area.w - 48, area.h - 72};
                canvas.Save(text);
                scroll->second =
                    std::max(0, canvas.Paragraph(text, options.content, t.ink, scroll->first) - text.h);
                canvas.Restore();
            };
            body->Set(L"accessibleName", options.title + L" " + options.content);
            body->input = [scroll](const WSInput& input)
            {
                if (input.type == WSInput::Type::Wheel)
                {
                    scroll->first = std::clamp(scroll->first + (input.delta > 0 ? 36 : -36), 0, scroll->second);
                }
                return true;
            };
            for (int i = 0; i < count; ++i)
            {
                auto choice = child.Find<WSButton>(L"choice" + std::to_wstring(i));
                if (!choice)
                {
                    throw std::runtime_error("Missing message action");
                }
                choice->Set(L"text", WSDialogState::Text(options.buttons[i]));
                choice->Set(L"appearance", i == initial ? L"primary" : L"normal");
                session->connections.push_back(choice->OnEvent(L"command",
                                                               [&child, i](WSEvent&)
                                                               {
                                                                   Finish(child, i);
                                                               }));
                session->connections.push_back(choice->OnEvent(
                    L"key",
                    [&child](WSEvent& e)
                    {
                        if (e.input && e.input->key == WSInput::Key::Escape)
                        {
                            e.PreventDefault();
                            Finish(child, -1);
                        }
                    },
                    true));
            }
            child.Focus(L"choice" + std::to_wstring(initial));
        },
        std::move(done));
}
