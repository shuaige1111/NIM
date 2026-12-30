#include "ui_components/WSDesktopPlatform.h"
#include <deque>

class WSToastQueue final : public std::enable_shared_from_this<WSToastQueue>
{
  public:
    struct Request
    {
        std::wstring text;
        int duration;
        WSToastPosition position;
        bool failed;
    };
    uintptr_t owner = 0;
    std::weak_ptr<WSWindow> active;
    std::deque<Request> pending;
    WSConnection dismiss, animation;
    bool opening = false;

    static std::map<uintptr_t, std::shared_ptr<WSToastQueue>>& Queues()
    {
        thread_local std::map<uintptr_t, std::shared_ptr<WSToastQueue>> queues;
        return queues;
    }
    static std::deque<WSNotification::Entry>& History()
    {
        thread_local std::deque<WSNotification::Entry> history;
        return history;
    }
    void Next()
    {
        auto parent = WSWindow::FromHandle(owner);
        if (!parent || pending.empty() || !active.expired() || opening)
        {
            return;
        }
        auto request = std::move(pending.front());
        pending.pop_front();
        const auto screen = parent->Screen();
        auto region = WSDesktopPlatform::Client(owner);
        int w = screen.Pixel(340), h = screen.Pixel(56), pad = screen.Pixel(18);
        int x = region.x + (region.w - w) / 2;
        int y = region.Bottom() - h - pad;
        if (request.position == WSToastPosition::Top)
        {
            y = region.y + pad;
        }
        else if (request.position == WSToastPosition::Center)
        {
            y = region.y + (region.h - h) / 2;
        }
        else if (request.position == WSToastPosition::BottomRight)
        {
            x = region.Right() - w - pad;
        }
        auto area = screen.pixels;
        x = std::clamp(x, area.x, std::max(area.x, area.Right() - w));
        y = std::clamp(y, area.y, std::max(area.y, area.Bottom() - h));
        opening = true;
        active = parent->Open(L"<Window size=\"340,56\" nativeframe=\"false\" shadowattached=\"false\">"
                              L"<VBox><WSToast name=\"toast\"/></VBox></Window>",
                              L"",
                              [=](WSWindow& window)
                              {
                                  window.PlacePopup(x, y, true);
                                  WSShadow::Apply(window);
                                  auto toast = window.Find<WSToast>(L"toast");
                                  if (!toast)
                                  {
                                      window.Close();
                                      return;
                                  }
                                  toast->Set(L"failed", request.failed ? L"true" : L"false");
                                  toast->Set(L"text", request.text);
                                  toast->Set(L"duration", std::to_wstring(request.duration));
                                  dismiss = toast->OnEvent(L"dismiss",
                                                           [&window](WSEvent&)
                                                           {
                                                               window.Close();
                                                           });
                                  auto weak = weak_from_this();
                                  auto effect = std::make_shared<WSAnimation>();
                                  effect->Start(screen.Pixel(10), 0, WSThemeManager::Current().animation);
                                  animation = window.Dispatcher().Repeat(
                                      std::chrono::milliseconds(16),
                                      [weak, effect, x, y]
                                      {
                                          if (auto self = weak.lock())
                                          {
                                              if (auto current = self->active.lock())
                                              {
                                                  current->PlacePopup(x, y + int(effect->Value()), true);
                                              }
                                              if (!effect->Active())
                                              {
                                                  self->animation.Disconnect();
                                              }
                                          }
                                      });
                                  window.OnClosed(
                                      [weak]
                                      {
                                          if (auto self = weak.lock())
                                          {
                                              self->active.reset();
                                              self->animation.Disconnect();
                                              self->dismiss.Disconnect();
                                              if (auto parent = WSWindow::FromHandle(self->owner))
                                              {
                                                  parent->Post(
                                                      [weak](WSWindow&)
                                                      {
                                                          if (auto next = weak.lock())
                                                          {
                                                              next->Next();
                                                          }
                                                      });
                                              }
                                          }
                                      });
                              });
        opening = false;
    }
};

class WSHistoryPanel final
{
  public:
    std::weak_ptr<WSNotificationCenter> table;
    std::vector<WSNotification::Entry> entries;
    void Refresh()
    {
        if (auto current = table.lock())
        {
            entries = WSNotification::History();
            std::vector<WSTable::WSRow> rows;
            for (const auto& entry : entries)
            {
                rows.push_back({entry.title, entry.text});
            }
            current->SetRows(std::move(rows));
        }
    }
    static std::vector<std::weak_ptr<WSHistoryPanel>>& Open()
    {
        thread_local std::vector<std::weak_ptr<WSHistoryPanel>> panels;
        return panels;
    }
    static void Update()
    {
        auto& panels = Open();
        panels.erase(std::remove_if(panels.begin(), panels.end(),
                                    [](auto& weak)
                                    {
                                        return weak.expired();
                                    }),
                     panels.end());
        auto copy = panels;
        for (auto& weak : copy)
        {
            if (auto panel = weak.lock())
            {
                panel->Refresh();
            }
        }
    }
};

void WSNotification::Toast(WSWindow& owner, std::wstring text, int milliseconds, WSToastPosition position,
                           bool failed)
{
    if (!owner.IsOpen() || text.empty())
    {
        return;
    }
    auto& queue = WSToastQueue::Queues()[owner.Handle()];
    if (!queue)
    {
        queue = std::make_shared<WSToastQueue>();
        queue->owner = owner.Handle();
        owner.OnClosed(
            [handle = owner.Handle()]
            {
                WSToastQueue::Queues().erase(handle);
            });
    }
    if (queue->pending.size() >= 64)
    {
        queue->pending.pop_front();
    }
    queue->pending.push_back({std::move(text), std::max(milliseconds, 0), position, failed});
    queue->Next();
}

void WSNotification::Dismiss(WSWindow& owner, bool clearQueue)
{
    auto& queues = WSToastQueue::Queues();
    auto it = queues.find(owner.Handle());
    if (it != queues.end())
    {
        if (clearQueue)
        {
            it->second->pending.clear();
        }
        if (auto active = it->second->active.lock())
        {
            active->Close();
        }
    }
}

// 通知中心只保存进程内的最近记录，桌面服务不可用时仍可查看。
bool WSNotification::Send(WSWindow& owner, const std::wstring& title, const std::wstring& text,
                          WSMessageKind kind)
{
    if (!owner.IsOpen())
    {
        return false;
    }
    auto& history = WSToastQueue::History();
    history.push_front({title, text, kind, std::chrono::system_clock::now()});
    if (history.size() > 100)
    {
        history.pop_back();
    }
    WSHistoryPanel::Update();
    if (WSDesktopPlatform::Notify(owner, title, text, kind))
    {
        return true;
    }
    Toast(owner, title + L"  " + text, 3600, WSToastPosition::BottomRight, kind == WSMessageKind::Error);
    return false;
}

std::vector<WSNotification::Entry> WSNotification::History()
{
    auto& history = WSToastQueue::History();
    return {history.begin(), history.end()};
}

void WSNotification::Clear()
{
    WSToastQueue::History().clear();
    WSHistoryPanel::Update();
}

void WSNotification::ShowCenter(WSWindow& owner)
{
    static const auto layout = LR"xml(<Window size="560,410" mininfo="380,260" nativeframe="false"
                caption="0,0,0,45" shadowattached="false">
        <VBox padding="14,10,14,14" childmargin="10">
          <HBox height="36" childmargin="8">
            <Label text="通知中心" textpadding="10,0,0,0" align="left,vcenter"/>
            <WSButton name="clear" text="清空" width="78"/>
            <WSButton name="dismiss" text="关闭" width="78"/>
          </HBox>
          <WSNotificationCenter name="history" items="标题|消息" widths="168|350" emptytext="暂无通知"/>
        </VBox>
    </Window>)xml";
    WSWindowManager::ShowOnce(owner, L"NIM.Notification", std::to_wstring(owner.Handle()), layout, L"通知中心",
                              [](WSWindow& window)
                              {
                                  auto table = window.Find<WSNotificationCenter>(L"history");
                                  auto panel = std::make_shared<WSHistoryPanel>();
                                  panel->table = table;
                                  WSHistoryPanel::Open().push_back(panel);
                                  panel->Refresh();
                                  table->changed = [&window, panel](const WSChange& event)
                                  {
                                      if (event.action == L"select" && event.index >= 0 &&
                                          event.index < int(panel->entries.size()))
                                      {
                                          auto& item = panel->entries[event.index];
                                          WSDialogs::Message(window, {item.title, item.text, item.kind});
                                      }
                                  };
                                  window.Find(L"clear")->changed = [](const WSChange&)
                                  {
                                      Clear();
                                  };
                                  window.Find(L"dismiss")->changed = [&window](const WSChange&)
                                  {
                                      window.Close();
                                  };
                                  WSShadow::Apply(window);
                              });
}
