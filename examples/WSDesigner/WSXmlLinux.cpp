#include "WSDesigner.h"
#include <libxml/xmlreader.h>
#include "duilib/Portable/Resources.h"
#include <cwctype>

// 只接受布局元素、属性和空白，导入时不展开外部实体。
bool WSLayoutReader::Read(const std::string& bytes, WSXmlElement& root, std::wstring& error)
{
    using Reader = std::unique_ptr<xmlTextReader, decltype(&xmlFreeTextReader)>;
    Reader reader(xmlReaderForMemory(bytes.data(), int(bytes.size()), nullptr, "UTF-8",
                                     XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING),
                  xmlFreeTextReader);
    auto r = reader.get();
    if (!r)
    {
        error = L"无法读取 XML";
        return false;
    }
    auto wide = [](const xmlChar* s)
    {
        return s ? NimResources::Wide(reinterpret_cast<const char*>(s)) : std::wstring{};
    };
    int rc = 0, count = 0;
    std::vector<WSXmlElement*> stack;
    while ((rc = xmlTextReaderRead(r)) == 1)
    {
        int type = xmlTextReaderNodeType(r);
        if (type == XML_READER_TYPE_ELEMENT)
        {
            if (++count > 2050 || stack.size() >= 48 || (stack.empty() && count > 1))
            {
                break;
            }
            auto& item = stack.empty() ? root : stack.back()->children.emplace_back();
            item.tag = wide(xmlTextReaderConstName(r));
            bool empty = xmlTextReaderIsEmptyElement(r) == 1;
            if (xmlTextReaderMoveToFirstAttribute(r) == 1)
            {
                do
                {
                    item.props[wide(xmlTextReaderConstName(r))] = wide(xmlTextReaderConstValue(r));
                } while (xmlTextReaderMoveToNextAttribute(r) == 1);
                xmlTextReaderMoveToElement(r);
            }
            if (!empty)
            {
                stack.push_back(&item);
            }
        }
        else if (type == XML_READER_TYPE_END_ELEMENT && !stack.empty())
        {
            stack.pop_back();
        }
        else if (type != XML_READER_TYPE_COMMENT && type != XML_READER_TYPE_WHITESPACE &&
                 type != XML_READER_TYPE_SIGNIFICANT_WHITESPACE && type != XML_READER_TYPE_XML_DECLARATION)
        {
            error = L"布局只支持元素和属性，请把文字写进 text 属性。";
            return false;
        }
    }
    if (rc != 0 || !count || !stack.empty())
    {
        error = L"XML 解析失败，请检查第 " + std::to_wstring(xmlTextReaderGetParserLineNumber(r)) +
                L" 行附近的标签和属性。";
        return false;
    }
    return true;
}
