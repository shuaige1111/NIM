#include "WSDesigner.h"
#include <cwctype>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <codecvt>
#include <locale>
#include <cstdio>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

bool WSDesigner::Name(const std::wstring& value)
{
    if (value.empty() || (!std::iswalpha(value.front()) && value.front() != L'_'))
    {
        return false;
    }
    for (auto ch : value)
    {
        if (!std::iswalnum(ch) && ch != L'_' && ch != L'-')
        {
            return false;
        }
    }
    return true;
}

std::wstring WSDesigner::Escape(const std::wstring& value)
{
    std::wstring out;
    for (auto ch : value)
    {
        switch (ch)
        {
        case L'&':
            out += L"&amp;";
            break;
        case L'<':
            out += L"&lt;";
            break;
        case L'>':
            out += L"&gt;";
            break;
        case L'"':
            out += L"&quot;";
            break;
        case L'\t':
            out += L"&#9;";
            break;
        case L'\r':
            out += L"&#13;";
            break;
        case L'\n':
            out += L"&#10;";
            break;
        default:
            out += ch;
            break;
        }
    }
    return out;
}

std::wstring WSDesigner::Wide(const std::string& s)
{
#ifdef _WIN32
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().from_bytes(s);
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(s);
#endif
}

std::string WSDesigner::Utf8(const std::wstring& s)
{
#ifdef _WIN32
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().to_bytes(s);
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(s);
#endif
}

void WSDesigner::BindFiles()
{
    Get(L"open")->changed = [this](const WSChange& e)
    {
        if (e.action == L"pick")
        {
            OpenFile(e.value);
        }
        else if (e.action == L"invalid")
        {
            Status(e.value);
        }
    };
    Get(L"save")->changed = [this](const WSChange& e)
    {
        if (e.action == L"pick")
        {
            WriteFile(e.value);
        }
        else if (e.action == L"invalid")
        {
            Status(L"请使用 .xml 扩展名并选择可写目录");
        }
    };
    Get(L"copy")->changed = [this](const WSChange&)
    {
        FinishInline(true);
        if (auto copy = Get(L"copy")->copy)
        {
            copy(mode_ == 2 ? Get(L"xmlInput")->text : ExportXml());
            Status(L"已复制布局 XML");
        }
    };
    Get(L"paste")->changed = [this](const WSChange&)
    {
        if (mode_ != 2)
        {
            ChangeMode(2);
            auto editor = Get<WSCodeEditor>(L"xmlInput");
            editor->SetText(L"");
            if (focus)
            {
                focus(L"xmlInput");
            }
            Status(L"在中间编辑器粘贴 XML，点击“应用 XML”导入。点击放弃修改可回到原画布。");
        }
        else
        {
            ChangeMode(0);
        }
    };
    Get(L"discard")->changed = [this](const WSChange&)
    {
        Get<WSCodeEditor>(L"xmlInput")->SetText(source_);
        ChangeMode(0);
        Status(L"已放弃未应用的 XML，画布保持不变。");
    };
}

bool WSDesigner::ChangeMode(int mode)
{
    if (mode < 0 || mode > 2)
    {
        return false;
    }
    FinishInline(true);
    CancelDrop();
    if (mode_ == 2 && mode != 2 && !ApplySource())
    {
        Get(L"view")->selected = 2;
        Get(L"view")->Refresh();
        return false;
    }
    if (mode == 2 && mode_ != 2)
    {
        source_ = ExportXml();
        Get<WSCodeEditor>(L"xmlInput")->SetText(source_);
        Get(L"paste")->Set(L"text", L"应用 XML");
    }
    if (mode_ == 1 && mode != 1)
    {
        Update();
    }
    mode_ = mode;
    selection_.clear();
    destination_ = -2;
    boxing_ = false;
    grab_ = over_ = -1;
    dragging_ = false;
    Get(L"view")->selected = mode;
    Get(L"view")->Refresh();
    Get<WSMdiArea>(L"editor")->Reopen(mode == 2 ? 1 : 0);
    if (mode != 2)
    {
        Get(L"paste")->Set(L"text", L"导入 XML");
    }
    Get(L"design")->Refresh();
    Describe();
    Status(mode == 2   ? L"可直接编辑 XML。Ctrl+A 全选，Ctrl+V 粘贴，再点“应用 XML”。"
           : mode == 1 ? L"预览中可操作控件，返回设计后恢复设计值。"
                       : L"拖放添加控件，双击文字或表格单元格直接编辑。");
    return true;
}

bool WSDesigner::ApplySource()
{
    auto editor = Get<WSCodeEditor>(L"xmlInput");
    if (editor->text == source_ || editor->text.empty())
    {
        return true;
    }
    if (!ImportXml(editor->text))
    {
        Status(lastError_ + L"   原画布已保留。");
        return false;
    }
    source_ = editor->text;
    return true;
}

void WSDesigner::OpenFile(const std::wstring& path)
{
    try
    {
        const auto file = std::filesystem::u8path(Utf8(path));
        std::ifstream stream(file, std::ios::binary | std::ios::ate);
        if (!stream)
        {
            return Status(L"无法打开文件   " + path);
        }
        auto length = stream.tellg();
        if (length <= 0 || length > 4 * 1024 * 1024)
        {
            return Status(L"请选择非空的 UTF-8 XML 文件，大小不超过 4 MiB。");
        }
        std::string bytes(size_t(length), '\0');
        stream.seekg(0);
        if (!stream.read(bytes.data(), std::streamsize(bytes.size())))
        {
            return Status(L"读取文件失败   " + path);
        }
        if (bytes.compare(0, 3, "\xef\xbb\xbf") == 0)
        {
            bytes.erase(0, 3);
        }
        auto xml = Wide(bytes);
        if (mode_ == 2 && !Get(L"xmlInput")->text.empty() && Get(L"xmlInput")->text != source_)
        {
            return Status(L"当前 XML 有未应用的修改，请先应用或放弃修改后再打开文件。");
        }
        if (!ImportXml(xml))
        {
            return Status(lastError_ + L"   原画布已保留。");
        }
        ChangeMode(0);
        Status(L"已打开 " + Wide(file.filename().u8string()) + L"    " + std::to_wstring(page_.items.size()) +
               L" 个控件");
    }
    catch (const std::exception&)
    {
        Status(L"文件编码或内容无效，请使用 UTF-8 XML。");
    }
}

// 先写到同目录的临时文件，完整写入成功后才替换用户选择的目标。
void WSDesigner::WriteFile(const std::wstring& path)
{
    FinishInline(true);
    if (mode_ == 2 && !ApplySource())
    {
        return;
    }
    try
    {
        auto bytes = std::string("\xef\xbb\xbf") + Utf8(ExportXml());
        if (bytes.size() > 4 * 1024 * 1024)
        {
            return Status(L"当前布局超过 4 MiB，未写入文件。");
        }
        auto target = std::filesystem::u8path(Utf8(path));
        auto temp = target;
        temp += ".tmp-" + std::to_string(WSWidget::WSClock::now().time_since_epoch().count());
#ifdef _WIN32
        auto* file = _wfopen(temp.c_str(), L"wbx");
#else
        auto* file = std::fopen(temp.c_str(), "wbx");
#endif
        if (!file)
        {
            return Status(L"无法写入所选目录   " + path);
        }
        bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        ok = std::fclose(file) == 0 && ok;
#ifdef _WIN32
        ok = ok &&
             ::MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
        ok = ok && std::rename(temp.c_str(), target.c_str()) == 0;
#endif
        if (!ok)
        {
            std::error_code ignored;
            std::filesystem::remove(temp, ignored);
            return Status(L"保存失败，原文件未替换。");
        }
        Status(L"已保存   " + path);
    }
    catch (const std::exception&)
    {
        Status(L"文件路径或 XML 编码无效，保存失败。");
    }
}

// 导出时按父子关系重新生成每一层画布的位置，列定义和普通属性走同一条转义路径。
std::wstring WSDesigner::ExportXml() const
{
    std::wostringstream out;
    auto attributes = [&](const Props& props)
    {
        for (const auto& entry : props)
        {
            out << L" " << entry.first << L"=\"" << Escape(entry.second) << L"\"";
        }
    };
    if (page_.window)
    {
        out << L"<Window";
        attributes(*page_.window);
        out << L">\n";
    }
    auto preserved = [&](auto&& self, const WSXmlElement& node, int depth) -> void
    {
        auto indent = std::wstring(depth * 2, L' ');
        out << indent << L"<" << node.tag;
        attributes(node.props);
        if (node.children.empty())
        {
            out << L" />\n";
            return;
        }
        out << L">\n";
        for (const auto& child : node.children)
        {
            self(self, child, depth + 1);
        }
        out << indent << L"</" << node.tag << L">\n";
    };
    auto write = [&](auto&& self, int index, int depth) -> void
    {
        if (index >= 0 && page_.items[index].missing)
        {
            preserved(preserved, *page_.items[index].missing, depth);
            return;
        }
        std::wstring indent(depth * 2, L' ');
        const auto& list = children_[index + 1];
        const auto& tag = index < 0 ? std::wstring(L"WSCanvasEditor") : page_.items[index].tag;
        auto props = index < 0 ? page_.canvas : page_.items[index].props;
        if (tag == L"WSCanvasEditor" && (!Automatic(props) || props.at(L"layout") == L"anchor"))
        {
            std::vector<std::wstring> positions;
            for (auto child : list)
            {
                const auto& r = page_.items[child].rect;
                positions.push_back(std::to_wstring(r.x) + L"," + std::to_wstring(r.y) + L"," +
                                    std::to_wstring(r.w) + L"," + std::to_wstring(r.h));
            }
            props[L"positions"] = Join(positions, L';');
        }
        out << indent << L"<" << tag;
        attributes(props);
        if (list.empty())
        {
            out << L" />\n";
            return;
        }
        out << L">\n";
        for (int child : list)
        {
            self(self, child, depth + 1);
        }
        out << indent << L"</" << tag << L">\n";
    };
    write(write, -1, page_.window ? 1 : 0);
    if (page_.window)
    {
        out << L"</Window>\n";
    }
    return out.str();
}

bool WSDesigner::AppendXml(Page& page, const WSXmlElement& node, int parent, NimRect rect)
{
    const bool root = parent == -2;
    int slot = -1;
    if (!root)
    {
        bool missing = !WSMetadata::Find(node.tag) && !IsLayout(node.tag) && node.tag != L"Button" &&
                       node.tag != L"Label" && node.tag != L"Control";
        if (page.items.size() >= 2048 || (missing && !WSRegistry::ValidName(node.tag)))
        {
            lastError_ = L"布局包含暂不支持的标签或超过 2048 个对象   " + node.tag;
            return false;
        }
        Item item{node.tag, rect, node.props, parent};
        auto& name = item.props[L"name"];
        if (name.empty())
        {
            name = NextName(page);
        }
        if (std::any_of(page.items.begin(), page.items.end(),
                        [&](const Item& previous)
                        {
                            return previous.props.at(L"name") == name;
                        }))
        {
            lastError_ = L"对象名称重复   " + name;
            return false;
        }
        if (node.tag == L"WSCanvasEditor")
        {
            item.props.erase(L"positions");
        }
        // 缺少插件时不解析它的子树，防止被当作内置控件重新生成或丢弃。
        if (missing)
        {
            item.missing = std::make_shared<const WSXmlElement>(node);
            page.items.push_back(std::move(item));
            return true;
        }
        slot = int(page.items.size());
        page.items.push_back(std::move(item));
    }
    std::vector<NimRect> positions;
    auto found = node.props.find(L"positions");
    if (node.tag == L"WSCanvasEditor" && found != node.props.end() &&
        (!WSCanvasEditor::ParsePositions(found->second, positions) || positions.size() != node.children.size()))
    {
        lastError_ = L"positions 必须为每个子控件提供一组 x,y,宽,高。";
        return false;
    }
    for (size_t i = 0; i < node.children.size(); ++i)
    {
        const auto& child = node.children[i];
        auto& spec = Definition(child.tag);
        auto number = [&](const wchar_t* key, int fallback)
        {
            auto it = child.props.find(key);
            return it == child.props.end() ? fallback : Integer(it->second, fallback);
        };
        NimRect r = positions.empty() ? NimRect{std::clamp(number(L"x", 12), 0, 32767),
                                                std::clamp(number(L"y", 12 + int(i % 400) * 52), 0, 32767),
                                                std::clamp(number(L"width", spec.width), 1, 32767),
                                                std::clamp(number(L"height", spec.height), 1, 32767)}
                                      : positions[i];
        if (!AppendXml(page, child, slot, r))
        {
            return false;
        }
    }
    return true;
}

// 解析、检查名称与坐标均在临时文档上完成，失败时不改变当前画布和撤销栈。
bool WSDesigner::ImportXml(const std::wstring& data)
{
    lastError_.clear();
    if (data.empty() || data.size() > 4194304 || data.find(L'\0') != std::wstring::npos)
    {
        lastError_ = L"请粘贴完整的 UTF-8 XML 布局。";
        return false;
    }
    try
    {
        WSXmlElement tree;
        auto bytes = Utf8(data);
        if (!WSLayoutReader::Read(bytes, tree, lastError_))
        {
            return false;
        }
        Page next;
        auto* root = &tree;
        if (root->tag == L"Window")
        {
            if (root->children.size() != 1)
            {
                lastError_ = L"Window 应有一个根布局控件。";
                return false;
            }
            next.window = root->props;
            root = &root->children.front();
        }
        WSXmlElement canvas;
        if (root->tag != L"WSCanvasEditor")
        {
            canvas.tag = L"WSCanvasEditor";
            canvas.children.push_back(std::move(*root));
            root = &canvas;
            auto& node = root->children.front();
            if (IsLayout(node.tag))
            {
                auto& props = node.props;
                // 顶层标准布局默认跟随窗口伸缩，避免导入后被固定在初始尺寸。
                if (next.window)
                {
                    canvas.props[L"layout"] = L"vertical";
                    canvas.props[L"inset"] = L"0";
                }
                int width = std::max(320, area_.w - 24);
                int height = std::max(240, area_.h - 24);
                if (next.window && next.window->count(L"size"))
                {
                    auto size = Split(next.window->at(L"size"), L',');
                    if (size.size() >= 2)
                    {
                        width = Integer(size[0], width);
                        height = Integer(size[1], height);
                    }
                }
                canvas.props[L"positions"] =
                    L"0,0," +
                    std::to_wstring(Integer(props.count(L"width") ? props.at(L"width") : L"", width)) + L"," +
                    std::to_wstring(Integer(props.count(L"height") ? props.at(L"height") : L"", height));
            }
        }
        next.canvas = root->props;
        next.canvas.erase(L"positions");
        if (!AppendXml(next, *root, -2, {}))
        {
            return false;
        }
        next.selected = next.items.empty() ? -1 : 0;
        Save();
        page_ = std::move(next);
        pageSelected_ = false;
        viewX_ = viewY_ = 0;
        column_ = 0;
        row_ = -1;
        Update();
        return true;
    }
    catch (const std::exception&)
    {
        lastError_ = L"无法读取 XML 内容，请检查文件编码和属性。";
        return false;
    }
}
