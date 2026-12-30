#include "Document.h"
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <sstream>
#include <stdexcept>
#include <charconv>

class NimXml final
{
  public:
    explicit NimXml(const std::string& data)
        : doc_(xmlReadMemory(data.data(), static_cast<int>(data.size()), nullptr, "UTF-8",
                             XML_PARSE_NONET | XML_PARSE_NOBLANKS),
               xmlFreeDoc)
    {
        if (!doc_ || doc_->intSubset || doc_->extSubset || !Root())
        {
            throw std::runtime_error("Invalid embedded XML");
        }
    }
    xmlNode* Root() const
    {
        return xmlDocGetRootElement(doc_.get());
    }
    static std::string Tag(xmlNode* node)
    {
        return reinterpret_cast<const char*>(node->name);
    }
    static NimNode::Props Properties(xmlNode* node)
    {
        NimNode::Props props;
        for (auto* a = node->properties; a; a = a->next)
        {
            auto* value = xmlNodeListGetString(node->doc, a->children, 1);
            if (value)
            {
                props[reinterpret_cast<const char*>(a->name)] = reinterpret_cast<const char*>(value);
                xmlFree(value);
            }
        }
        return props;
    }

  private:
    std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)> doc_;
};

std::string NimNode::Get(const std::string& key, const std::string& fallback) const
{
    auto it = props.find(key);
    return it == props.end() ? fallback : it->second;
}

int NimNode::Number(const std::string& key, int fallback) const
{
    auto s = Get(key);
    int result = 0;
    return std::from_chars(s.data(), s.data() + s.size(), result).ec == std::errc{} ? result : fallback;
}

NimInsets NimNode::Insets(const std::string& key) const
{
    NimInsets result;
    const auto value = Get(key);
    if (value.empty())
    {
        return {};
    }
    std::istringstream input(value);
    char comma;
    input >> result.left >> comma >> result.top >> comma >> result.right >> comma >> result.bottom;
    return result;
}

// 同步布局和命中检测使用的字段，避免只改了控件内部的 XML 属性。
void NimNode::SyncProperty(const std::wstring& key, const std::wstring& value)
{
    static const std::set<std::wstring> fields = {L"name",   L"visible",  L"enabled",   L"width",
                                                  L"height", L"minwidth", L"minheight", L"margin"};
    if (!fields.count(key))
    {
        return;
    }
    props[NimResources::Utf8(key)] = NimResources::Utf8(value);
    if (key == L"name")
    {
        name = value;
    }
    else if (key == L"visible" || key == L"enabled")
    {
        bool& flag = key == L"visible" ? visible : enabled;
        flag = value.empty() || value == L"true" || value == L"1";
    }
    else if (key == L"width")
    {
        width = Number("width", -1);
    }
    else if (key == L"height")
    {
        height = Number("height", -1);
    }
    else if (key == L"minwidth")
    {
        minWidth = Number("minwidth");
    }
    else if (key == L"minheight")
    {
        minHeight = Number("minheight");
    }
    else if (key == L"margin")
    {
        margin = Insets("margin");
    }
}

NimDocument::NimDocument(const NimResources& resources) : resources_(resources)
{
    NimXml xml(resources.Layout("global.xml"));
    for (auto* c = xml.Root()->children; c; c = c->next)
    {
        if (c->type != XML_ELEMENT_NODE)
        {
            continue;
        }
        auto p = NimXml::Properties(c);
        const auto name = p["name"];
        if (NimXml::Tag(c) == "Class")
        {
            p.erase("name");
            styles_.emplace(name, std::move(p));
        }
        else if (NimXml::Tag(c) == "TextColor")
        {
            colors_[name] = std::stoul(p["value"].substr(1), nullptr, 16);
        }
        else if (NimXml::Tag(c) == "Font")
        {
            fonts_[p["id"]] = {std::stoi(p["size"]), p["bold"] == "true"};
        }
    }
}

uint32_t NimDocument::Color(const std::string& name, uint32_t fallback) const
{
    auto it = colors_.find(name);
    return it == colors_.end() ? fallback : it->second;
}

NimDocument::Font NimDocument::Typeface(const std::string& name) const
{
    auto it = fonts_.find(name);
    return it == fonts_.end() ? Font{} : it->second;
}

// 共享原来的主题和表单，先应用样式，再让节点自己的属性覆盖样式。
std::unique_ptr<NimNode> NimDocument::Load(const std::string& path) const
{
    // 库内的短布局直接使用内存 XML，其他布局仍从当前主题加载。
    NimXml xml(!path.empty() && path.front() == '<' ? path : resources_.Layout(path));
    auto build = [&](auto&& self, xmlNode* node) -> std::unique_ptr<NimNode>
    {
        auto n = std::make_unique<NimNode>();
        n->tag = NimXml::Tag(node);
        auto p = NimXml::Properties(node);
        n->style = p["class"];
        auto style = styles_.find(n->style);
        if (style != styles_.end())
        {
            n->props = style->second;
        }
        for (auto& item : p)
        {
            n->props[item.first] = item.second;
        }
        n->name = NimResources::Wide(n->Get("name"));
        n->SetText(NimResources::Wide(n->Get("text")));
        n->padding = n->Insets("padding");
        n->margin = n->Insets("margin");
        n->width = n->Number("width", -1);
        n->height = n->Number("height", -1);
        n->minWidth = n->Number("minwidth");
        n->minHeight = n->Number("minheight");
        n->gap = n->Number("childmargin");
        n->wrap = n->Number("wrapat");
        n->visible = n->Get("visible") != "false";
        n->enabled = n->Get("enabled") != "false";
        n->checked = n->Get("selected") == "true";
        n->readonly = n->Get("readonly") == "true";
        n->password = n->Get("password") == "true";
        if (n->tag == "Window")
        {
            auto size = n->Insets("size");
            n->width = size.left ? size.left : -1;
            n->height = size.top ? size.top : -1;
        }
        if (n->tag == "WSGrid")
        {
            n->grid = std::make_unique<NimGrid>();
        }
        // WSGrid 使用节点表格及 Present 数据模型，WSGridEx 由通用控件工厂创建。
        if (n->tag.rfind("WS", 0) == 0 && !nodeTags_.count(n->tag))
        {
            n->widget = WSWidget::Create(NimResources::Wide(n->tag));
            if (!n->widget)
            {
                throw std::runtime_error("Unknown WS widget: " + n->tag);
            }
            WSWidget::WSProps props;
            for (const auto& entry : n->props)
            {
                props.emplace(NimResources::Wide(entry.first), NimResources::Wide(entry.second));
            }
            n->widget->Configure(std::move(props));
            n->visible = n->visible && n->Get("visible") != "0";
            n->enabled = n->enabled && n->Get("enabled") != "0";
            n->hostProperties = n->widget->BindHostProperties(
                [node = n.get()](const auto& key, const auto& value)
                {
                    node->SyncProperty(key, value);
                });
        }
        if (n->tag == "WSSelect")
        {
            std::wistringstream list(NimResources::Wide(n->Get("choices")));
            std::wstring item;
            while (std::getline(list, item, L'|'))
            {
                n->items.push_back(item);
            }
            n->Select(n->Number("index"));
        }
        for (auto* c = node->children; c; c = c->next)
        {
            if (c->type == XML_ELEMENT_NODE)
            {
                n->Add(self(self, c));
            }
        }
        return n;
    };
    return build(build, xml.Root());
}

void NimNode::Add(std::unique_ptr<NimNode> child)
{
    child->parent = this;
    children.push_back(std::move(child));
}

void NimNode::Visit(const std::function<void(NimNode&)>& fn)
{
    fn(*this);
    for (auto& child : children)
    {
        child->Visit(fn);
    }
}

NimNode* NimNode::Find(const std::wstring& key)
{
    if (name == key)
    {
        return this;
    }
    for (auto& child : children)
    {
        if (auto* n = child->Find(key))
        {
            return n;
        }
    }
    return nullptr;
}

void NimNode::SetText(const std::wstring& value)
{
    if (tag == "WSSelect")
    {
        Choose(value);
        return;
    }
    text = value;
    undo.reset();
    anchor = caret = static_cast<int>(value.size());
    offset = 0;
}

void NimNode::Select(int i)
{
    index = items.empty() ? -1 : std::clamp(i, 0, static_cast<int>(items.size()) - 1);
    text = index < 0 ? L"" : items[index];
}

bool NimNode::Choose(const std::wstring& value)
{
    auto at = std::find(items.begin(), items.end(), value);
    if (at == items.end())
    {
        return false;
    }
    Select(static_cast<int>(at - items.begin()));
    return true;
}

void NimNode::SetItems(std::vector<std::wstring> choices, int i)
{
    items = std::move(choices);
    Select(i);
}
