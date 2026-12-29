#include "WSFoundation.h"
#include "WSMetadata.h"
#include "WSEvent.h"
#include <cwctype>
#include "WSPaint.h"
#include "WSOverlay.h"
#include <sstream>
#include <iomanip>

class WSStyleState final
{
  public:
    WSThemeType mode = WSThemeType::FluentLight;
    WSDensity density = WSDensity::Normal;
    uint32_t accent = 0;
    std::vector<std::weak_ptr<WSWidget>> items;
    std::map<std::pair<uintptr_t, std::wstring>, std::weak_ptr<WSCommand>> keys;
    static WSStyleState& Instance()
    {
        static thread_local WSStyleState data;
        return data;
    }
};
WSTheme WSThemeManager::Palette(WSThemeType mode, WSDensity density)
{
    WSTheme result;
    switch (mode)
    {
    case WSThemeType::FluentLight:
        result = {0xfff5f7fb, 0xffffffff, 0xffd5dce9, 0xff1b2b46, 0xff596b84,
                  0xff435bd1, 0xffe6ecff, 0xffc53e51, 0xffb77714};
        break;
    case WSThemeType::FluentDark:
        result = {0xff212637, 0xff191d2a, 0xff414966, 0xffeff2fc, 0xffb3bdd6,
                  0xff92abff, 0xff303f6c, 0xffff8595, 0xffffc275};
        break;
    case WSThemeType::Office:
        result = {0xfff3f6fb, 0xffffffff, 0xffc8d2de, 0xff222f45, 0xff48627a, 0xff235daa, 0xffdceafa};
        result.radius = 2;
        break;
    case WSThemeType::IDE:
        result = {0xff29303a, 0xff20242c, 0xff414954, 0xffdfe6f2, 0xffafbccc,
                  0xff79c8ea, 0xff274660, 0xffff737d, 0xffedbe6b};
        result.radius = 3;
        break;
    case WSThemeType::Minimal:
        result = {0xfffafafa, 0xffffffff, 0xffe0e3e7, 0xff202124, 0xff656c78, 0xff156e60, 0xffe2f6ee};
        result.radius = 1;
        break;
    }
    if (density == WSDensity::Compact)
    {
        result.row = 24;
        result.font = 12;
        result.gap = 4;
    }
    if (density == WSDensity::Comfortable)
    {
        result.row = 38;
        result.font = 15;
        result.gap = 8;
    }
    return result;
}

WSThemeType WSThemeManager::Mode()
{
    return WSStyleState::Instance().mode;
}

WSTheme WSThemeManager::Current()
{
    auto& data = WSStyleState::Instance();
    auto result = Palette(data.mode, data.density);
    if (data.accent)
    {
        result.accent = data.accent;
        result.tint = WSPainter::Blend(result.surface, data.accent, .16);
    }
    return result;
}

void WSThemeManager::Track(const std::weak_ptr<WSWidget>& item)
{
    auto& items = WSStyleState::Instance().items;
    if (items.size() % 128 == 127)
    {
        items.erase(std::remove_if(items.begin(), items.end(),
                                   [](const auto& x)
                                   {
                                       return x.expired();
                                   }),
                    items.end());
    }
    items.push_back(item);
}

// UI 线程只保存弱引用，更新主题时跳过已经销毁的页面。
void WSThemeManager::Update()
{
    const auto items = WSStyleState::Instance().items;
    for (auto& weak : items)
    {
        if (auto item = weak.lock())
        {
            item->Appearance();
            item->InvalidateMeasure();
        }
    }
}

void WSThemeManager::SetTheme(WSThemeType mode)
{
    WSStyleState::Instance().mode = mode;
    Update();
}

void WSThemeManager::SetAccentColor(uint32_t color)
{
    WSStyleState::Instance().accent = color;
    Update();
}

void WSThemeManager::SetDensity(WSDensity density)
{
    WSStyleState::Instance().density = density;
    Update();
}

void WSAnimation::Start(double from, double to, int duration, Ease ease)
{
    from_ = from;
    to_ = to;
    duration_ = std::max(0, duration);
    easing_ = ease;
    start_ = WSWidget::WSClock::now();
}

double WSAnimation::Value(WSWidget::WSClock::time_point now) const
{
    double t =
        duration_
            ? std::clamp(std::chrono::duration<double, std::milli>(now - start_).count() / duration_, 0., 1.)
            : 1.;
    if (easing_ == Ease::OutCubic)
    {
        t = 1 - std::pow(1 - t, 3);
    }
    if (easing_ == Ease::InOut)
    {
        t = t * t * (3 - 2 * t);
    }
    return from_ + (to_ - from_) * t;
}

bool WSAnimation::Active() const
{
    return WSWidget::WSClock::now() < start_ + std::chrono::milliseconds(duration_);
}

WSConnection WSWidget::Subscribe(WSListener listener)
{
    auto weak = weak_from_this();
    if (!listener || weak.expired())
    {
        return {};
    }
    const size_t token = ++serial_;
    listeners_[token] = std::move(listener);
    return WSConnection(
        [weak, token]()
        {
            if (auto item = weak.lock())
            {
                item->listeners_.erase(token);
            }
        });
}

// 订阅者允许在回调中解除订阅，当前事件不再调用已解绑对象。
void WSWidget::Publish(const WSChange& change)
{
    auto keep = weak_from_this().lock();
    WSInspector::Event(*this, change);
    const auto observers = listeners_;
    auto primary = changed;
    auto command = command_;
    WSEvent event{change.action, *this, nullptr, &change};
    auto deliver = [&]
    {
        if (primary && change.action.rfind(L"property:", 0) != 0)
        {
            primary(change);
        }
        for (const auto& pair : observers)
        {
            if (listeners_.count(pair.first))
            {
                pair.second(change);
            }
        }
    };
    if (HasRoutes())
    {
        Route(event, deliver);
    }
    else
    {
        deliver();
    }
    if (!event.prevented && command &&
        (change.action == L"command" || change.action == L"change" || change.action == L"action"))
    {
        command->Execute();
    }
}

void WSWidget::BindCommand(const std::shared_ptr<WSCommand>& command)
{
    if (command_ == command)
    {
        return;
    }
    command_ = command;
    if (command)
    {
        command->Attach(shared_from_this());
    }
    Refresh();
}

WSCommand::WSCommand(std::function<void()> fn) : execute_(std::move(fn))
{
}

void WSCommand::Attach(const std::shared_ptr<WSWidget>& w)
{
    clients_.push_back(w);
    Sync();
}

void WSCommand::Sync()
{
    auto end = std::remove_if(clients_.begin(), clients_.end(),
                              [this](auto& weak)
                              {
                                  auto w = weak.lock();
                                  if (!w || w->Command().get() != this)
                                  {
                                      return true;
                                  }
                                  w->Refresh();
                                  return false;
                              });
    clients_.erase(end, clients_.end());
}

void WSCommand::Check(bool value)
{
    checked_ = value;
    Sync();
}

void WSCommand::Enable(bool value)
{
    enabled_ = value;
    Sync();
}

bool WSCommand::Execute()
{
    if (!enabled_ || !execute_)
    {
        return false;
    }
    execute_();
    return true;
}

std::wstring WSShortcutManager::Normalize(const std::wstring& key)
{
    std::wstring result;
    for (auto c : key)
    {
        if (!std::iswspace(c))
        {
            result += wchar_t(std::towupper(c));
        }
    }
    if (result.rfind(L"SHIFT+CTRL+", 0) == 0)
    {
        result.replace(0, 11, L"CTRL+SHIFT+");
    }
    return result;
}

bool WSShortcutManager::Occupied(const std::wstring& key, uintptr_t window)
{
    auto& keys = WSStyleState::Instance().keys;
    auto it = keys.find({window, Normalize(key)});
    return it != keys.end() && !it->second.expired();
}

bool WSShortcutManager::Bind(const std::wstring& key, const std::shared_ptr<WSCommand>& command,
                             uintptr_t window)
{
    auto canonical = Normalize(key);
    if (!command || canonical.empty() || Occupied(canonical, window))
    {
        return false;
    }
    WSStyleState::Instance().keys[{window, canonical}] = command;
    return true;
}

void WSShortcutManager::Remove(const std::wstring& key, uintptr_t window)
{
    WSStyleState::Instance().keys.erase({window, Normalize(key)});
}

void WSShortcutManager::ClearWindow(uintptr_t window)
{
    auto& keys = WSStyleState::Instance().keys;
    for (auto it = keys.begin(); it != keys.end();)
    {
        if ((window && it->first.first == window) || it->second.expired())
        {
            it = keys.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

bool WSShortcutManager::Invoke(const std::wstring& key, uintptr_t window)
{
    auto canonical = Normalize(key);
    if (auto focused = WSWidget::Focused(window))
    {
        // 编辑器先处理常用编辑组合键，避免全局命令截走复制、粘贴和撤销。
        static const std::set<std::wstring> editing = {L"CTRL+A", L"CTRL+C", L"CTRL+V",      L"CTRL+X",
                                                       L"CTRL+Z", L"CTRL+Y", L"CTRL+SHIFT+Z"};
        if (focused->tag == L"WSHotkeyEdit" ||
            ((focused->AcceptsText() || focused->CanPaste()) && editing.count(canonical)))
        {
            return false;
        }
    }
    auto& keys = WSStyleState::Instance().keys;
    for (uintptr_t id : {window, uintptr_t(0)})
    {
        auto it = keys.find({id, canonical});
        if (it != keys.end())
        {
            if (auto cmd = it->second.lock())
            {
                return cmd->Execute();
            }
            keys.erase(it);
        }
    }
    return false;
}

bool WSProperty::Apply(WSWidget& target, const std::wstring& name, const Value& value)
{
    if (name.empty())
    {
        return false;
    }
    if (auto number = std::get_if<double>(&value); number && !std::isfinite(*number))
    {
        return false;
    }
    std::wostringstream out;
    out.imbue(std::locale::classic());
    out << std::boolalpha << std::setprecision(17);
    std::visit(
        [&](const auto& v)
        {
            out << v;
        },
        value);
    if (WSMetadata::Property(target.tag, name) && !WSMetadata::Validate(target.tag, name, out.str()))
    {
        return false;
    }
    target.Set(name, out.str());
    return true;
}

WSProperty::Value WSProperty::Read(const WSWidget& target, const std::wstring& name, const Value& fallback)
{
    const auto raw = target.Get(name);
    if (!target.Properties().count(name))
    {
        return fallback;
    }
    if (std::holds_alternative<std::wstring>(fallback))
    {
        return raw;
    }
    if (std::holds_alternative<bool>(fallback))
    {
        if (raw == L"true" || raw == L"1")
        {
            return true;
        }
        if (raw == L"false" || raw == L"0")
        {
            return false;
        }
        return fallback;
    }
    std::wistringstream in(raw);
    in.imbue(std::locale::classic());
    if (std::holds_alternative<double>(fallback))
    {
        double d;
        if (in >> d && in.eof() && std::isfinite(d))
        {
            return d;
        }
    }
    else
    {
        int i;
        if (in >> i && in.eof())
        {
            return i;
        }
    }
    return fallback;
}
