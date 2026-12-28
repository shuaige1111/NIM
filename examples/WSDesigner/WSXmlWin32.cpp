#include "WSDesigner.h"
#include <windows.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <wrl/client.h>

// 使用系统 XML 解析器。禁止 DTD，限制嵌套深度，不从布局中读取外部资源。
bool WSLayoutReader::Read(const std::string& bytes, WSXmlElement& root, std::wstring& error)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IStream> stream;
    stream.Attach(::SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()), UINT(bytes.size())));
    ComPtr<IXmlReader> xml;
    if (!stream ||
        FAILED(
            ::CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void**>(xml.GetAddressOf()), nullptr)) ||
        FAILED(xml->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(xml->SetProperty(XmlReaderProperty_MaxElementDepth, 48)) || FAILED(xml->SetInput(stream.Get())))
    {
        error = L"无法创建 XML 读取器";
        return false;
    }
    std::vector<WSXmlElement*> stack;
    int count = 0;
    HRESULT hr;
    XmlNodeType type;
    while ((hr = xml->Read(&type)) == S_OK)
    {
        if (type == XmlNodeType_Element)
        {
            if (++count > 2050 || stack.size() >= 48 || (stack.empty() && count > 1))
            {
                break;
            }
            auto& item = stack.empty() ? root : stack.back()->children.emplace_back();
            const wchar_t* key = nullptr;
            if (xml->GetQualifiedName(&key, nullptr) != S_OK)
            {
                break;
            }
            item.tag = key;
            const bool empty = xml->IsEmptyElement() != FALSE;
            if (xml->MoveToFirstAttribute() == S_OK)
            {
                do
                {
                    const wchar_t* value = nullptr;
                    if (xml->GetQualifiedName(&key, nullptr) != S_OK || xml->GetValue(&value, nullptr) != S_OK)
                    {
                        error = L"属性名或属性值无效";
                        return false;
                    }
                    item.props[key] = value;
                } while (xml->MoveToNextAttribute() == S_OK);
                xml->MoveToElement();
            }
            if (!empty)
            {
                stack.push_back(&item);
            }
        }
        else if (type == XmlNodeType_EndElement && !stack.empty())
        {
            stack.pop_back();
        }
        else if (type != XmlNodeType_Comment && type != XmlNodeType_Whitespace &&
                 type != XmlNodeType_XmlDeclaration)
        {
            error = L"布局只支持元素和属性，请把文字写进 text 属性。";
            return false;
        }
    }
    if (hr != S_FALSE || !count || !stack.empty())
    {
        UINT line = 0;
        xml->GetLineNumber(&line);
        error = L"XML 解析失败，请检查第 " + std::to_wstring(line) + L" 行附近的标签和属性。";
        return false;
    }
    return true;
}
