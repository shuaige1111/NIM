#include "Scene.h"
#include "duilib/Widgets/WSText.h"
#include "duilib/Widgets/WSOverlay.h"
#include <cmath>
#include <stdexcept>

NimNode* NimScene::Find(const std::wstring& name) const
{
    return Active() ? Active()->Find(name) : nullptr;
}

void NimScene::TickWidgets()
{
    const auto now = WSWidget::WSClock::now();
    const auto widgets = animated_;
    for (auto& weak : widgets)
    {
        if (auto widget = weak.lock())
        {
            if (widget->Tick(now))
            {
                widget->InvalidatePaint(widget->Bounds());
            }
        }
    }
}

void NimScene::Focus(NimNode* next)
{
    if (next == focus_)
    {
        return;
    }
    auto previous = focus_ ? focus_->widget : nullptr;
    auto focusWidget = next ? next->widget : nullptr;
    focus_ = next;
    const auto revision = ++focusId;
    if (onFocus)
    {
        onFocus();
    }
    dirty = true;
    if (previous)
    {
        previous->SetFocused(false);
    }
    if (focusWidget && revision == focusId)
    {
        focusWidget->window = nativeWindow;
        focusWidget->SetFocused(true);
    }
}

void NimScene::CancelPointer()
{
    if (pressed_ && pressed_->widget)
    {
        pressed_->widget->Input({WSInput::Type::Cancel});
    }
    if (pressed_ && pressed_->grid)
    {
        pressed_->grid->resize = -1;
        pressed_->grid->drag = 0;
    }
    hot_ = pressed_ = popup_ = nullptr;
    dirty = true;
}

// 移除旧页面前清除焦点、拖动和弹出列表，防止事件引用已释放的控件。
void NimScene::Replace(NimNode& host, std::unique_ptr<NimNode> child)
{
    CancelPointer();
    Focus(nullptr);
    previousFocus_ = nullptr;
    host.children.clear();
    host.scrollY = host.scrollX = 0;
    host.Add(std::move(child));
    dirty = true;
}

void NimScene::Open(std::unique_ptr<NimNode> content)
{
    if (dialog)
    {
        Dismiss();
    }
    previousFocus_ = focus_;
    CancelPointer();
    Focus(nullptr);
    dialog = std::move(content);
    Arrange(width, height);
}

void NimScene::Dismiss()
{
    if (!dialog)
    {
        return;
    }
    CancelPointer();
    Focus(nullptr);
    dialog.reset();
    Focus(previousFocus_);
    previousFocus_ = nullptr;
}

void NimScene::Arrange(int w, int h)
{
    width = w;
    height = h;
    if (root)
    {
        root->Arrange({0, 0, w, h});
    }
    if (dialog)
    {
        int dw = std::min(std::max(1, w - 16), dialog->width > 0 ? dialog->width : 480);
        int dh = std::min(std::max(1, h - 16), dialog->height > 0 ? dialog->height : 350);
        dialog->Arrange({(w - dw) / 2, (h - dh) / 2, dw, dh});
    }
}

NimRect NimScene::Cursor() const
{
    if (focus_ && focus_->widget)
    {
        return WSInputMethod::Caret(*focus_->widget);
    }
    return focus_ ? focus_->rect.Inset(6, 2) : NimRect{};
}

int NimScene::CursorKind() const
{
    if (hot_ && hot_->Editable())
    {
        return 1;
    }
    if (hot_ && hot_->Interactive())
    {
        return 2;
    }
    return 0;
}

void NimScene::Activate(NimNode& node)
{
    if (!node.enabled)
    {
        return;
    }
    if (node.tag == "WSSelect")
    {
        if (node.items.empty())
        {
            return;
        }
        popup_ = &node;
        over_ = node.index;
        const int rows = std::min(8, int(node.items.size()));
        first_ = std::clamp(node.index - rows + 1, 0, int(node.items.size()) - rows);
        const int w = std::min(width, std::max(node.rect.w, 108)), h = rows * 29;
        list_ = {std::clamp(node.rect.x, 0, width - w),
                 std::max(0, node.rect.Bottom() + h > height ? node.rect.y - h : node.rect.Bottom()), w, h};
        dirty = true;
        return;
    }
    if (node.tag == "WSRadio")
    {
        auto group = node.Get("group");
        Active()->Visit(
            [&](NimNode& item)
            {
                if (item.tag == "WSRadio" && item.Get("group") == group)
                {
                    item.checked = &item == &node;
                }
            });
    }
    else if (node.tag == "WSCheck")
    {
        node.checked = !node.checked;
    }
    dirty = true;
    auto name = node.name;
    if (!name.empty() && command)
    {
        command(name);
    }
}

void NimScene::SelectItem(int index)
{
    auto* node = popup_;
    popup_ = nullptr;
    if (!node || index < 0 || index >= int(node->items.size()))
    {
        return;
    }
    node->Select(index);
    auto name = node->name;
    dirty = true;
    if (selection)
    {
        selection(name);
    }
}

void NimScene::Down(NimCanvas& canvas, int x, int y, bool twice, bool right, bool shift, bool ctrl)
{
    WSInput input{WSInput::Type::Press, x, y};
    input.ctrl = ctrl;
    if (WSOverlay::Route(nativeWindow, input) || WSInspector::Route(nativeWindow, input))
    {
        dirty = true;
        return;
    }
    // 切页和下一次点击可能在同一批 X11 消息中到达，命中前先更新新页面的布局。
    if (dirty)
    {
        Arrange(width, height);
    }
    dirty = true;
    if (popup_)
    {
        if (list_.Has(x, y))
        {
            return SelectItem(first_ + (y - list_.y) / 29);
        }
        auto* old = popup_;
        popup_ = nullptr;
        if (old->rect.Has(x, y))
        {
            return;
        }
    }
    auto* node = Active()->Hit(x, y);
    if (!node || !node->enabled)
    {
        return;
    }
    if (!node->Interactive())
    {
        Focus(nullptr);
        if (!dialog && y < root->Insets("caption").bottom && !right)
        {
            if (twice && onMaximize)
            {
                onMaximize();
            }
            else if (moveWindow)
            {
                moveWindow(x, y);
            }
        }
        return;
    }
    if (right && !node->grid && !node->widget)
    {
        return;
    }
    Focus(node);
    pressed_ = right ? nullptr : node;
    if (node->widget)
    {
        using T = WSInput::Type;
        WSInput input{right ? T::Context : twice ? T::Double : T::Press, x, y};
        input.shift = shift;
        input.ctrl = ctrl;
        node->widget->Input(input);
        if (onFocus)
        {
            onFocus();
        }
        return;
    }
    if (node->Editable())
    {
        node->MoveCaret(canvas, x, false);
        if (twice)
        {
            node->anchor = 0;
            node->caret = node->text.size();
        }
        return;
    }
    if (node->grid)
    {
        GridPress(canvas, *node, x, y, twice, right);
    }
}

// 只有声明接收全部按键的控件捕获中键和右键。其余控件沿用原来的菜单事件。
bool NimScene::AuxiliaryDown(int x, int y, bool right, bool shift, bool ctrl)
{
    if (pressed_ || popup_ || !Active())
    {
        return false;
    }
    if (dirty)
    {
        Arrange(width, height);
    }
    auto* node = Active()->Hit(x, y);
    if (!node || !node->enabled || !node->widget || node->Get("pointerbuttons") != "all")
    {
        return false;
    }
    Focus(node);
    pressed_ = node;
    dirty = true;
    using T = WSInput::Type;
    WSInput input{right ? T::RightPress : T::MiddlePress, x, y};
    input.shift = shift;
    input.ctrl = ctrl;
    node->widget->Input(input);
    return true;
}

void NimScene::Motion(NimCanvas& canvas, int x, int y)
{
    Motion(canvas, x, y, false, false);
}

void NimScene::Motion(NimCanvas& canvas, int x, int y, bool shift, bool ctrl)
{
    if (WSOverlay::Route(nativeWindow, {WSInput::Type::Move, x, y}))
    {
        return;
    }

    if (popup_)
    {
        int item = list_.Has(x, y) ? first_ + (y - list_.y) / 29 : -1;
        if (item != over_)
        {
            over_ = item;
            dirty = true;
        }
        return;
    }
    auto* node = Active()->Hit(x, y);
    if (hot_ != node)
    {
        if (hot_ && hot_->widget)
        {
            hot_->widget->Input({WSInput::Type::Leave});
        }
        if (hot_ && hot_->grid)
        {
            hot_->grid->hover = -1;
        }
        hot_ = node;
        dirty = true;
    }
    auto* target = pressed_ ? pressed_ : node;
    if (target && target->widget && target->enabled)
    {
        WSInput move{WSInput::Type::Move, x, y};
        move.shift = shift;
        move.ctrl = ctrl;
        target->widget->Input(move);
        return;
    }
    if (node && node->grid)
    {
        auto& gridState = *node->grid;
        int row = gridState.Row(y - node->rect.y);
        if (row != gridState.hover)
        {
            gridState.hover = row;
            dirty = true;
        }
    }
    if (!pressed_)
    {
        return;
    }
    if (pressed_->Editable())
    {
        pressed_->MoveCaret(canvas, x, true);
        dirty = true;
    }
    else if (pressed_->grid)
    {
        GridMotion(*pressed_, x, y);
    }
}

void NimScene::Up(int x, int y)
{
    if (WSOverlay::EditingColor(nativeWindow))
    {
        WSOverlay::Route(nativeWindow, {WSInput::Type::Release, x, y});
    }
    auto* node = pressed_;
    pressed_ = nullptr;
    if (!node)
    {
        return;
    }
    if (node->widget)
    {
        node->widget->Input({WSInput::Type::Release, x, y});
        dirty = true;
        return;
    }
    if (node->grid)
    {
        node->grid->resize = -1;
        node->grid->drag = 0;
        return;
    }
    // 按下和抬起都必须落在同一可见控件上，滚动后不能点中被裁剪的区域。
    if (!node->Editable() && Active()->Hit(x, y) == node)
    {
        Activate(*node);
    }
}

void NimScene::Wheel(int x, int y, int delta, bool horizontal)
{
    WSInput pointer{WSInput::Type::Wheel, x, y, delta};
    if (WSOverlay::Route(nativeWindow, pointer) || WSInspector::Route(nativeWindow, pointer))
    {
        dirty = true;
        return;
    }

    dirty = true;
    if (popup_)
    {
        first_ = std::clamp(first_ + delta, 0, int(popup_->items.size()) - list_.h / 29);
        over_ = -1;
        return;
    }
    for (auto* node = Active()->Hit(x, y); node; node = node->parent)
    {
        if (node->widget && node->enabled)
        {
            WSInput input{WSInput::Type::Wheel, x, y, delta};
            input.shift = horizontal;
            if (node->widget->Input(input))
            {
                return;
            }
        }
        if (node->grid && (node->grid->maxY_ || node->grid->maxX_))
        {
            auto& gridState = *node->grid;
            int beforeX = gridState.x_, beforeY = gridState.y_;
            gridState.Scroll(3 * delta, horizontal);
            if (beforeX != gridState.x_ || beforeY != gridState.y_)
            {
                return;
            }
        }
        if ((horizontal || !node->maxY) && node->maxX)
        {
            node->scrollX = std::clamp(node->scrollX + delta * 56, 0, node->maxX);
            return;
        }
        if (node->maxY)
        {
            node->scrollY = std::clamp(node->scrollY + delta * 56, 0, node->maxY);
            return;
        }
    }
}

void NimScene::Navigate(bool reverse)
{
    std::vector<NimNode*> choices;
    auto add = [&](auto&& self, NimNode& node) -> void
    {
        if (!node.visible || !node.enabled || node.rect.w <= 0 || node.rect.h <= 0)
        {
            return;
        }
        if (node.Interactive() && (!node.widget || node.widget->TabStop()))
        {
            choices.push_back(&node);
        }
        for (int i = 0; i < int(node.children.size()); ++i)
        {
            if (node.tag != "TabBox" || i == node.tab)
            {
                self(self, *node.children[i]);
            }
        }
    };
    add(add, *Active());
    if (choices.empty())
    {
        return;
    }
    const int size = choices.size();
    int i = std::find(choices.begin(), choices.end(), focus_) - choices.begin();
    if (i == size)
    {
        i = reverse ? size - 1 : 0;
    }
    else
    {
        i = (i + size + (reverse ? -1 : 1)) % size;
    }
    Focus(choices[i]);
    if (!focus_)
    {
        return;
    }
    for (auto* node = focus_->parent; node; node = node->parent)
    {
        if (node->maxY)
        {
            if (focus_->rect.y < node->rect.y)
            {
                node->scrollY -= node->rect.y - focus_->rect.y;
            }
            else if (focus_->rect.Bottom() > node->rect.Bottom())
            {
                node->scrollY += focus_->rect.Bottom() - node->rect.Bottom();
            }
        }
    }
}

void NimScene::Paste(const std::wstring& text)
{
    if (WSOverlay::EditingColor(nativeWindow))
    {
        WSOverlay::Route(nativeWindow, {WSInput::Type::Key, 0, 0, 0, WSInput::Key::Paste, text});
        return;
    }
    if (!Editing() && !(focus_ && focus_->widget && focus_->widget->CanPaste()))
    {
        return;
    }
    if (focus_->widget)
    {
        focus_->widget->Input({WSInput::Type::Key, 0, 0, 0, WSInput::Key::Paste, text});
        dirty = true;
        return;
    }
    NimInput event;
    event.text = text;
    focus_->Edit(event, copy);
    dirty = true;
}

void NimScene::Key(const NimInput& event)
{
    using K = NimInput::Key;
    const auto key = event.key;
    dirty = true;
    WSInput overlayKey{WSInput::Type::Key};
    if (WSOverlay::EditingColor(nativeWindow))
    {
        if (event.ctrl && key == K::V && paste)
        {
            return paste();
        }
        overlayKey.text = event.text;
        if (event.ctrl && (key == K::C || key == K::A))
        {
            overlayKey.key = key == K::C ? WSInput::Key::Copy : WSInput::Key::SelectAll;
        }
        else if (key == K::Back || key == K::Delete)
        {
            overlayKey.key = key == K::Back ? WSInput::Key::Back : WSInput::Key::Delete;
        }
        else if (key == K::Left || key == K::Right)
        {
            overlayKey.key = key == K::Left ? WSInput::Key::Left : WSInput::Key::Right;
        }
    }
    if (key == K::Up)
    {
        overlayKey.key = WSInput::Key::Up;
    }
    if (key == K::Down)
    {
        overlayKey.key = WSInput::Key::Down;
    }
    if (key == K::Enter)
    {
        overlayKey.key = WSInput::Key::Enter;
    }
    if (key == K::Escape)
    {
        overlayKey.key = WSInput::Key::Escape;
    }
    if (WSOverlay::Route(nativeWindow, overlayKey) || WSInspector::Route(nativeWindow, overlayKey))
    {
        return;
    }
    if (!popup_ && !dialog && event.ctrl && event.letter)
    {
        const auto chord =
            std::wstring(event.shift ? L"Ctrl+Shift+" : L"Ctrl+") + wchar_t(event.letter - 'a' + 'A');
        if (WSShortcutManager::Invoke(chord, nativeWindow))
        {
            return;
        }
    }
    if (popup_)
    {
        if (key == K::Enter)
        {
            return SelectItem(over_);
        }
        if (key == K::Escape || key == K::Tab)
        {
            popup_ = nullptr;
            return;
        }
        if (key == K::Up || key == K::Down)
        {
            over_ = std::clamp(over_ + (key == K::Up ? -1 : 1), 0, int(popup_->items.size()) - 1);
            first_ = std::clamp(first_, over_ - list_.h / 29 + 1, over_);
        }
        return;
    }
    // 组合键在窗口声明，输入框、对话框、下拉列表优先处理自己的按键。
    if (root && !dialog && command && !Editing() && (event.letter || key == K::Enter))
    {
        std::string name = "key-";
        if (event.ctrl)
        {
            name += "ctrl-";
        }
        if (event.shift)
        {
            name += "shift-";
        }
        name += key == K::Enter ? "enter" : std::string(1, event.letter);
        auto action = root->Get(name);
        if (!action.empty())
        {
            command(NimResources::Wide(action));
            return;
        }
    }
    if (focus_ && focus_->widget && key != K::Tab)
    {
        for (auto* item = focus_; item; item = item->parent)
        {
            if (!item->visible || !item->enabled || item->rect.w <= 0 || item->rect.h <= 0)
            {
                Focus(nullptr);
                return;
            }
        }
        using W = WSInput::Key;
        if (event.ctrl && key == K::V && paste)
        {
            return paste();
        }
        WSInput input{WSInput::Type::Key};
        input.ctrl = event.ctrl;
        input.shift = event.shift;
        input.text = event.text;
        switch (key)
        {
        case K::Left:
            input.key = W::Left;
            break;
        case K::Right:
            input.key = W::Right;
            break;
        case K::Up:
            input.key = W::Up;
            break;
        case K::Down:
            input.key = W::Down;
            break;
        case K::Home:
            input.key = W::Home;
            break;
        case K::End:
            input.key = W::End;
            break;
        case K::Enter:
            input.key = W::Enter;
            break;
        case K::Escape:
            input.key = W::Escape;
            break;
        case K::Back:
            input.key = W::Back;
            break;
        case K::Delete:
            input.key = W::Delete;
            break;
        case K::Space:
            input.key = W::Space;
            break;
        case K::A:
            if (event.ctrl)
            {
                input.key = W::SelectAll;
            }
            break;
        case K::X:
            if (event.ctrl)
            {
                input.key = W::Cut;
            }
            break;
        case K::C:
            if (event.ctrl)
            {
                input.key = W::Copy;
            }
            break;
        default:
            break;
        }
        if (event.ctrl && (event.letter == 'z' || event.letter == 'y'))
        {
            input.key = event.letter == 'y' || event.shift ? W::Redo : W::Undo;
        }
        if (focus_->tag == "WSHotkeyEdit" && event.ctrl && event.letter)
        {
            input.text.assign(1, wchar_t(event.letter));
        }
        if (focus_->widget->Input(input) || key != K::Escape)
        {
            return;
        }
    }
    if (key == K::Escape)
    {
        if (dialog)
        {
            Dismiss();
        }
        else
        {
            Focus(nullptr);
        }
        return;
    }
    if (key == K::Tab)
    {
        return Navigate(event.shift);
    }
    auto* node = focus_;
    if (node && node->grid)
    {
        return GridKey(*node, event);
    }
    if (node && !node->Editable() &&
        (key == K::Enter || key == K::Space || (key == K::Down && node->tag == "WSSelect")))
    {
        return Activate(*node);
    }
    if (key == K::Enter)
    {
        if (command)
        {
            command(L"enter");
        }
        return;
    }
    if (!node || !node->Editable())
    {
        return;
    }
    if (event.ctrl && key == K::V && paste)
    {
        return paste();
    }
    if (node->maxY && (key == K::Prev || key == K::Next))
    {
        node->scrollY = std::clamp(node->scrollY + (key == K::Prev ? -1 : 1) * node->rect.h, 0, node->maxY);
        return;
    }
    node->Edit(event, copy);
}
