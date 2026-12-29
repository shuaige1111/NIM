#ifdef NIM_ENABLE_ACCESSIBILITY
#include "WSAccessibleLinux.h"
#include <cwctype>

using WSAct = WSAccessibleAction;
using WSRole = WSAccessibleRole;

GVariant* WSAccessibleLinux::Call(const Target& t, const char* iface, const char* method, GVariant* args)
{
    const std::string_view m = method, interface = iface;
    if (m == "GetItems")
    {
        return Cache();
    }
    const auto& n = t.node;
    if (!t.application && !n.id)
    {
        return nullptr;
    }
    auto window = t.tree ? t.tree->Window() : 0;
    auto tuple = [](GVariant* item)
    {
        return g_variant_new_tuple(&item, 1);
    };
    auto boolean = [](bool b)
    {
        return g_variant_new("(b)", int(b));
    };
    auto number = [](int v)
    {
        return g_variant_new("(i)", v);
    };
    auto str = [](const std::wstring& text)
    {
        return g_variant_new("(s)", NimResources::Utf8(text).c_str());
    };
    auto integer = [args](int i = 0)
    {
        gint v = 0;
        g_variant_get_child(args, i, "i", &v);
        return v;
    };
    auto natural = [args](int i = 0)
    {
        guint v = 0;
        g_variant_get_child(args, i, "u", &v);
        return v;
    };
    auto string = [args](int i = 0)
    {
        const gchar* s = nullptr;
        g_variant_get_child(args, i, "&s", &s);
        return NimResources::Wide(s ? s : "");
    };
    auto child = [&](int index)
    {
        if (index < 0)
        {
            return Ref(1, 0);
        }
        if (t.application)
        {
            auto windows = WSAccessibility::Windows();
            return size_t(index) < windows.size() ? Ref(windows[index], WSAccessibilityTree::Root) : Ref(1, 0);
        }
        return Ref(window, t.tree->Child(n.id, size_t(index)));
    };
    auto perform = [&](WSAct action, const std::wstring& text = {}, int a = 0, int b = 0)
    {
        return t.tree && t.tree->Perform(n.id, action, text, a, b);
    };
    if (m == "GetLocale")
    {
        return g_variant_new("(s)", g_get_language_names()[0]);
    }
    if (m == "GetApplicationBusAddress")
    {
        return g_variant_new("(s)", "");
    }
    if (m == "GetApplication")
    {
        return tuple(Ref(0, 0));
    }
    if (m == "GetChildAtIndex")
    {
        return tuple(child(integer()));
    }
    if (m == "GetChildren")
    {
        return Children(t);
    }
    if (m == "GetIndexInParent")
    {
        if (t.application)
        {
            return number(-1);
        }
        if (n.parent)
        {
            return number(t.tree->Index(n.id));
        }
        auto windows = WSAccessibility::Windows();
        return number(int(std::find(windows.begin(), windows.end(), window) - windows.begin()));
    }
    if (m == "GetRole")
    {
        return g_variant_new("(u)", Role(t));
    }
    if (m == "GetRoleName" || m == "GetLocalizedRoleName")
    {
        return str(t.application ? L"application" : WSAccessibility::RoleName(n.role));
    }
    if (m == "GetState")
    {
        return tuple(States(t));
    }
    if (m == "GetInterfaces")
    {
        GVariantBuilder list;
        g_variant_builder_init(&list, G_VARIANT_TYPE("as"));
        for (const auto& name : Names(t))
        {
            g_variant_builder_add(&list, "s", name.c_str());
        }
        return tuple(g_variant_builder_end(&list));
    }
    if (m == "GetRelationSet")
    {
        GVariantBuilder relations;
        g_variant_builder_init(&relations, G_VARIANT_TYPE("a(ua(so))"));
        if (n.labelledBy)
        {
            GVariantBuilder list;
            g_variant_builder_init(&list, G_VARIANT_TYPE("a(so)"));
            g_variant_builder_add_value(&list, Ref(window, n.labelledBy));
            g_variant_builder_add(&relations, "(u@a(so))", 2u, g_variant_builder_end(&list));
        }
        return tuple(g_variant_builder_end(&relations));
    }
    if (m == "GetAttributes" && interface == "org.a11y.atspi.Accessible")
    {
        GVariantBuilder attributes;
        g_variant_builder_init(&attributes, G_VARIANT_TYPE("a{ss}"));
        if (!n.automationId.empty())
        {
            g_variant_builder_add(&attributes, "{ss}", "id", NimResources::Utf8(n.automationId).c_str());
        }
        if (n.state.expandable)
        {
            g_variant_builder_add(&attributes, "{ss}", "level", std::to_string(n.depth).c_str());
        }
        return tuple(g_variant_builder_end(&attributes));
    }
    if (!t.tree)
    {
        return nullptr;
    }
    auto local = [&](unsigned type)
    {
        auto r = n.bounds;
        if (type == 1 || type == 2)
        {
            auto origin = t.tree->Node(type == 2 ? n.parent : WSAccessibilityTree::Root).bounds;
            r.x -= origin.x;
            r.y -= origin.y;
        }
        return r;
    };
    if (m == "GetSize")
    {
        return g_variant_new("(ii)", n.bounds.w, n.bounds.h);
    }
    if (m == "GetLayer")
    {
        return g_variant_new("(u)", n.parent ? 3u : 7u);
    }
    if (m == "GetMDIZOrder")
    {
        return g_variant_new("(n)", 0);
    }
    if (m == "GetAlpha")
    {
        return g_variant_new("(d)", 1.);
    }
    if (m == "GrabFocus")
    {
        return boolean(perform(WSAct::Focus));
    }
    if (m == "ScrollTo" || m == "ScrollToPoint")
    {
        return boolean(perform(WSAct::ScrollIntoView));
    }
    if (m == "GetExtents" || m == "GetPosition")
    {
        auto r = local(natural());
        if (m == "GetPosition")
        {
            return g_variant_new("(ii)", r.x, r.y);
        }
        return g_variant_new("((iiii))", r.x, r.y, r.w, r.h);
    }
    if (m == "Contains" || m == "GetAccessibleAtPoint")
    {
        auto r = local(natural(2));
        int x = integer(), y = integer(1);
        if (m == "Contains")
        {
            return boolean(r.Has(x, y));
        }
        return tuple(Ref(window, r.Has(x, y) ? t.tree->Hit(x - r.x + n.bounds.x, y - r.y + n.bounds.y) : 0));
    }
    if (interface == "org.a11y.atspi.Action")
    {
        auto actions = Actions(t);
        if (m == "GetActions")
        {
            GVariantBuilder list;
            g_variant_builder_init(&list, G_VARIANT_TYPE("a(sss)"));
            for (auto& entry : actions)
            {
                g_variant_builder_add(&list, "(sss)", entry.first, entry.first, "");
            }
            return tuple(g_variant_builder_end(&list));
        }
        auto index = integer();
        if (index < 0 || size_t(index) >= actions.size())
        {
            return nullptr;
        }
        if (m == "DoAction")
        {
            return boolean(perform(actions[index].second));
        }
        return g_variant_new("(s)", m == "GetKeyBinding" ? "" : actions[index].first);
    }
    if (interface == "org.a11y.atspi.TableCell")
    {
        if (m == "GetRowColumnSpan")
        {
            return g_variant_new("(biiii)", TRUE, n.row, n.column, 1, 1);
        }
        return tuple(g_variant_new_array(G_VARIANT_TYPE("(so)"), nullptr, 0));
    }
    if (interface == "org.a11y.atspi.Selection" || interface == "org.a11y.atspi.Table")
    {
        auto columns = std::max(1, n.columns);
        auto indexOf = [&](int row, int col)
        {
            if (row < 0 || row >= n.rows || col < 0 || col >= columns ||
                int64_t(row) * columns + col > 2147483646)
            {
                return -1;
            }
            return row * columns + col;
        };
        auto select = [&](int index)
        {
            return index >= 0 && t.tree->Perform(t.tree->Child(n.id, size_t(index)), WSAct::Select);
        };
        int picked = indexOf(n.row, std::max(0, n.column));
        if (m == "GetSelectedRows" || m == "GetSelectedColumns")
        {
            int value = m == "GetSelectedRows" ? n.row : n.column;
            return tuple(
                g_variant_new_fixed_array(G_VARIANT_TYPE_INT32, &value, picked < 0 ? 0 : 1, sizeof(gint32)));
        }
        int a = integer();
        if (m == "GetSelectedChild")
        {
            return tuple(child(a == 0 ? picked : -1));
        }
        if (m == "SelectChild")
        {
            return boolean(select(a));
        }
        if (m == "IsChildSelected")
        {
            return boolean(a >= 0 && picked == a);
        }
        if (m == "GetAccessibleAt")
        {
            return tuple(child(indexOf(a, integer(1))));
        }
        if (m == "GetIndexAt")
        {
            return number(indexOf(a, integer(1)));
        }
        if (m == "GetRowAtIndex")
        {
            return number(a < 0 ? -1 : a / columns);
        }
        if (m == "GetColumnAtIndex")
        {
            return number(a < 0 ? -1 : a % columns);
        }
        if (m == "GetRowDescription")
        {
            return str(std::to_wstring(a + 1));
        }
        if (m == "GetColumnDescription")
        {
            auto w = t.tree->Widget(n.id);
            return str(w && a >= 0 && a < int(w->items.size()) ? w->items[a] : L"");
        }
        if (m == "GetRowExtentAt" || m == "GetColumnExtentAt")
        {
            return number(1);
        }
        if (m == "GetRowHeader" || m == "GetColumnHeader")
        {
            return tuple(Ref(1, 0));
        }
        if (m == "IsRowSelected")
        {
            return boolean(n.row == a && a >= 0);
        }
        if (m == "IsColumnSelected")
        {
            return boolean(n.column == a && n.row >= 0);
        }
        if (m == "IsSelected")
        {
            return boolean(indexOf(a, integer(1)) == picked && picked >= 0);
        }
        if (m == "AddRowSelection")
        {
            return boolean(select(indexOf(a, 0)));
        }
        if (m == "AddColumnSelection")
        {
            return boolean(select(indexOf(std::max(n.row, 0), a)));
        }
        if (m == "GetRowColumnExtentsAtIndex")
        {
            return g_variant_new("(biiiib)", a >= 0 && a / columns < n.rows, a / columns, a % columns, 1, 1,
                                 a == picked);
        }
    }
    if (n.state.password)
    {
        return nullptr;
    }
    const auto& text = n.role == WSRole::Text ? n.name : n.value;
    int length = int(text.size());
    auto offset = [&](int pos)
    {
        return std::clamp(pos, 0, length);
    };
    if (interface == "org.a11y.atspi.EditableText")
    {
        if (m == "SetTextContents")
        {
            return boolean(perform(WSAct::SetValue, string()));
        }
        auto next = text;
        auto a = offset(integer());
        if (m == "InsertText")
        {
            auto input = string(1);
            if (integer(2) >= 0)
            {
                input = input.substr(0, size_t(integer(2)));
            }
            next.insert(a, input);
        }
        else
        {
            auto b = std::max(a, offset(integer(1)));
            if (m == "CopyText" || m == "CutText")
            {
                auto w = t.tree->Widget(n.id);
                if (w && w->copy)
                {
                    w->copy(next.substr(a, b - a));
                }
                if (m == "CopyText")
                {
                    return g_variant_new("()");
                }
            }
            next.erase(a, b - a);
        }
        return boolean(perform(WSAct::SetValue, next));
    }
    if (m == "GetText")
    {
        int a = offset(integer()), b = integer(1) < 0 ? length : offset(integer(1));
        return str(text.substr(a, std::max(0, b - a)));
    }
    if (m == "SetCaretOffset")
    {
        return boolean(perform(WSAct::SetSelection, {}, integer(), integer()));
    }
    if (m == "GetCharacterAtOffset")
    {
        auto i = integer();
        return number(i >= 0 && i < length ? int(text[i]) : -1);
    }
    if (m == "GetNSelections")
    {
        return number(n.anchor != n.caret);
    }
    if (m == "GetSelection")
    {
        return g_variant_new("(ii)", int(std::min(n.caret, n.anchor)), int(std::max(n.caret, n.anchor)));
    }
    if (m == "AddSelection" || m == "SetSelection")
    {
        int start = m == "SetSelection" ? 1 : 0;
        return boolean(perform(WSAct::SetSelection, {}, integer(start), integer(start + 1)));
    }
    if (m == "RemoveSelection")
    {
        return boolean(perform(WSAct::SetSelection, {}, int(n.caret), int(n.caret)));
    }
    if (m == "GetCharacterExtents" || m == "GetRangeExtents")
    {
        auto origin = local(natural(m == "GetCharacterExtents" ? 1 : 2));
        auto boxes = t.tree->TextBounds(
            n.id, offset(integer()), m == "GetCharacterExtents" ? offset(integer()) + 1 : offset(integer(1)));
        if (boxes.empty())
        {
            return g_variant_new("(iiii)", 0, 0, 0, 0);
        }
        auto r = boxes.front();
        for (auto& line : boxes)
        {
            int right = std::max(r.Right(), line.Right()), bottom = std::max(r.Bottom(), line.Bottom());
            r.x = std::min(r.x, line.x);
            r.y = std::min(r.y, line.y);
            r.w = right - r.x;
            r.h = bottom - r.y;
        }
        return g_variant_new("(iiii)", r.x + origin.x - n.bounds.x, r.y + origin.y - n.bounds.y, r.w, r.h);
    }
    if (m == "GetOffsetAtPoint")
    {
        auto origin = local(natural(2));
        return number(
            t.tree->TextOffset(n.id, integer() - origin.x + n.bounds.x, integer(1) - origin.y + n.bounds.y));
    }
    if (m == "GetAttributeValue")
    {
        return str(L"");
    }
    if (m == "GetAttributes" || m == "GetAttributeRun")
    {
        return g_variant_new("(@a{ss}ii)", g_variant_new_array(G_VARIANT_TYPE("{ss}"), nullptr, 0), 0, length);
    }
    if (m == "GetDefaultAttributes" || m == "GetDefaultAttributeSet")
    {
        return tuple(g_variant_new_array(G_VARIANT_TYPE("{ss}"), nullptr, 0));
    }
    if (m == "GetStringAtOffset" || m == "GetTextBeforeOffset" || m == "GetTextAtOffset" ||
        m == "GetTextAfterOffset")
    {
        auto unit = natural(1);
        int a = offset(integer());
        auto split = [&](wchar_t c)
        {
            return unit == 1 || unit == 2 ? std::iswspace(c) != 0 : c == L'\n';
        };
        if (m == "GetTextBeforeOffset")
        {
            a = std::max(0, a - 1);
        }
        if (m == "GetTextAfterOffset")
        {
            if (unit)
            {
                while (a < length && !split(text[a]))
                {
                    ++a;
                }
            }
            a = std::min(length, a + 1);
        }
        int b = std::min(length, a + 1);
        if (unit && a < length)
        {
            while (a > 0 && !split(text[a - 1]))
            {
                --a;
            }
            while (b < length && !split(text[b]))
            {
                ++b;
            }
        }
        return g_variant_new("(sii)", NimResources::Utf8(text.substr(a, b - a)).c_str(), a, b);
    }
    return nullptr;
}

void WSAccessibleLinux::Signal(const char* path, const char* signal, const char* detail, int first, int second,
                               GVariant* value)
{
    if (!bus_ || busName_.empty())
    {
        return;
    }
    g_dbus_connection_emit_signal(bus_, nullptr, path, "org.a11y.atspi.Event.Object", signal,
                                  g_variant_new("(siiv@a{sv})", detail, first, second, value,
                                                g_variant_new_array(G_VARIANT_TYPE("{sv}"), nullptr, 0)),
                                  nullptr);
}

void WSAccessibleLinux::Notify(uintptr_t window, WSAccessibleEvent event, const WSAccessibleNode& before,
                               const WSAccessibleNode& n)
{
    if (!bus_ || busName_.empty())
    {
        return;
    }
    auto path = Path(window, n.id);
    auto data = g_variant_new_int32(0);
    switch (event)
    {
    case WSAccessibleEvent::Structure:
        Signal(path.c_str(), "PropertyChange", "accessible-child-count", 0, 0, data);
        break;
    case WSAccessibleEvent::State:
        Signal(path.c_str(), "StateChanged",
               before.state.checked != n.state.checked     ? "checked"
               : before.state.expanded != n.state.expanded ? "expanded"
                                                           : "enabled",
               before.state.checked != n.state.checked     ? n.state.checked
               : before.state.expanded != n.state.expanded ? n.state.expanded
                                                           : n.state.enabled,
               0, data);
        break;
    case WSAccessibleEvent::Focus:
        if (before.id)
        {
            Signal(Path(window, before.id).c_str(), "StateChanged", "focused", 0, 0, g_variant_new_int32(0));
        }
        if (n.id)
        {
            Signal(path.c_str(), "StateChanged", "focused", 1, 0, data);
        }
        else
        {
            g_variant_unref(data);
        }
        break;
    case WSAccessibleEvent::Selection:
        Signal(path.c_str(), n.role == WSRole::Edit ? "TextCaretMoved" : "SelectionChanged", "", int(n.caret),
               0, data);
        break;
    case WSAccessibleEvent::Name:
    case WSAccessibleEvent::Value:
        g_variant_unref(data);
        Signal(path.c_str(), "PropertyChange",
               event == WSAccessibleEvent::Name ? "accessible-name" : "accessible-value", 0, 0,
               g_variant_new_string(
                   NimResources::Utf8(event == WSAccessibleEvent::Name ? n.name : n.value).c_str()));
        break;
    case WSAccessibleEvent::Text:
        g_variant_unref(data);
        if (!before.value.empty())
        {
            Signal(path.c_str(), "TextChanged", "delete", 0, int(before.value.size()),
                   g_variant_new_string(NimResources::Utf8(before.value).c_str()));
        }
        if (!n.value.empty())
        {
            Signal(path.c_str(), "TextChanged", "insert", 0, int(n.value.size()),
                   g_variant_new_string(NimResources::Utf8(n.value).c_str()));
        }
        break;
    case WSAccessibleEvent::Bounds:
        g_variant_unref(data);
        Signal(path.c_str(), "BoundsChanged", "", 0, 0,
               g_variant_new("(iiii)", n.bounds.x, n.bounds.y, n.bounds.w, n.bounds.h));
        break;
    }
}

void WSAccessibleLinux::Remove(uintptr_t window)
{
    if (bus_ && !busName_.empty())
    {
        Signal(Path(0, 0).c_str(), "ChildrenChanged", "remove", -1, 0, Ref(window, WSAccessibilityTree::Root));
    }
}

#endif
