#include "StdAfx.h"
#include "core/NimLog.h"
#include "duilib/Platform/Win32/WSHost.h"
#include <cwchar>
#include <iterator>
#include <string_view>
#include <unordered_map>

namespace ui 
{

WindowBuilder::WindowBuilder()
{

}

Box* WindowBuilder::Create(STRINGorID xml, CreateControlCallback pCallback, 
	Window* pManager, Box* pParent, Box* pUserDefinedBox)
{
	if (IS_INTRESOURCE(xml.m_lpstr)) {
		NimLog::Error("ui.xml.invalid_source");
		return nullptr;
	}
	const bool loaded = *xml.m_lpstr == L'<' ? m_xml.Load(xml.m_lpstr) : m_xml.LoadFromFile(xml.m_lpstr);
	if (!loaded) {
		NimLog::Error("ui.xml.load_failed");
		return nullptr;
	}

	return Create(pCallback, pManager, pParent, pUserDefinedBox);
}

Box* WindowBuilder::Create(CreateControlCallback pCallback, Window* pManager, Box* pParent, Box* pUserDefinedBox)
{
	m_createControlCallback = pCallback;
	CMarkupNode root = m_xml.GetRoot();
	if( !root.IsValid() ) return NULL;

	if( pManager ) {
		std::wstring strClass;
		int nAttributes = 0;
		std::wstring strName;
		std::wstring strValue;
		LPTSTR pstr = NULL;
		strClass = root.GetName();

		if( strClass == _T("Global") )
		{
			int nAttributes = root.GetAttributeCount();
			for( int i = 0; i < nAttributes; i++ ) {
				strName = root.GetAttributeName(i);
				strValue = root.GetAttributeValue(i);
				if( strName == _T("disabledfontcolor") ) {
					GlobalManager::SetDefaultDisabledTextColor(strValue);
				} 
				else if( strName == _T("defaultfontcolor") ) {	
					GlobalManager::SetDefaultTextColor(strValue);
				}
				else if( strName == _T("linkfontcolor") ) {
					DWORD clrColor = GlobalManager::GetTextColor(strValue);
					GlobalManager::SetDefaultLinkFontColor(clrColor);
				} 
				else if( strName == _T("linkhoverfontcolor") ) {
					DWORD clrColor = GlobalManager::GetTextColor(strValue);
					GlobalManager::SetDefaultLinkHoverFontColor(clrColor);
				} 
				else if( strName == _T("selectedcolor") ) {
					DWORD clrColor = GlobalManager::GetTextColor(strValue);
					GlobalManager::SetDefaultSelectedBkColor(clrColor);
				}
			}
		}
		else if( strClass == _T("Window") ) {
			if( pManager->GetHWND() ) {
				int nAttributes = root.GetAttributeCount();
				for( int i = 0; i < nAttributes; i++ ) {
					strName = root.GetAttributeName(i);
					strValue = root.GetAttributeValue(i);
					if( strName == _T("size") ) {
						LPTSTR pstr = NULL;
						int cx = _tcstol(strValue.c_str(), &pstr, 10);	ASSERT(pstr);    
						int cy = _tcstol(pstr + 1, &pstr, 10);	ASSERT(pstr); 
						pManager->SetInitSize(cx, cy);
					} 
					else if( strName == _T("heightpercent") ) {
						double lfHeightPercent = _ttof(strValue.c_str());
						pManager->SetHeightPercent(lfHeightPercent);

						MONITORINFO oMonitor = {}; 
						oMonitor.cbSize = sizeof(oMonitor);
						::GetMonitorInfo(::MonitorFromWindow(pManager->GetHWND(), MONITOR_DEFAULTTOPRIMARY), &oMonitor);
						int nWindowHeight = int((oMonitor.rcWork.bottom - oMonitor.rcWork.top) * lfHeightPercent);
						int nMinHeight = pManager->GetMinInfo().cy;
						int nMaxHeight = pManager->GetMaxInfo().cy;
						if (nMinHeight != 0 && nWindowHeight < nMinHeight) {
							nWindowHeight = nMinHeight;
						}
						if (nMaxHeight != 0 && nWindowHeight > nMaxHeight) {
							nWindowHeight = nMaxHeight;
						}

						CSize xy = pManager->GetInitSize();
						pManager->SetInitSize(xy.cx, nWindowHeight, false, false);
					}
					else if( strName == _T("sizebox") ) {
						UiRect rcSizeBox;
						LPTSTR pstr = NULL;
						rcSizeBox.left = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);    
						rcSizeBox.top = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr);    
						rcSizeBox.right = _tcstol(pstr + 1, &pstr, 10);  ASSERT(pstr);    
						rcSizeBox.bottom = _tcstol(pstr + 1, &pstr, 10); ASSERT(pstr);    
						pManager->SetSizeBox(rcSizeBox);
					}
					else if( strName == _T("caption") ) {
						UiRect rcCaption;
						LPTSTR pstr = NULL;
						rcCaption.left = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);    
						rcCaption.top = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr);    
						rcCaption.right = _tcstol(pstr + 1, &pstr, 10);  ASSERT(pstr);    
						rcCaption.bottom = _tcstol(pstr + 1, &pstr, 10); ASSERT(pstr);
						pManager->SetCaptionRect(rcCaption);
					}
					else if( strName == _T("textid") ) {
						pManager->SetTextId(strValue);
					}
					else if( strName == _T("roundcorner") ) {
						LPTSTR pstr = NULL;
						int cx = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);    
						int cy = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr); 
						pManager->SetRoundCorner(cx, cy);
					} 
					else if( strName == _T("mininfo") ) {
						LPTSTR pstr = NULL;
						int cx = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);    
						int cy = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr); 
						pManager->SetMinInfo(cx, cy);
					}
					else if( strName == _T("maxinfo") ) {
						LPTSTR pstr = NULL;
						int cx = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);    
						int cy = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr); 
						pManager->SetMaxInfo(cx, cy);
					}
					else if( strName == _T("shadowattached") ) {
						pManager->SetShadowAttached(strValue == _T("true"));
					}
					else if (strName == _T("shadowimage")) {
						pManager->SetShadowImage(strValue);
					}
					else if (strName == _T("shadowcorner")) {
						UiRect rc;
						LPTSTR pstr = NULL;
						rc.left = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);
						rc.top = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr);
						rc.right = _tcstol(pstr + 1, &pstr, 10);  ASSERT(pstr);
						rc.bottom = _tcstol(pstr + 1, &pstr, 10); ASSERT(pstr);
						pManager->SetShadowCorner(rc);
					}
					else if (strName == _T("alphafixcorner") || strName == _T("custom_shadow")) {
						UiRect rc;
						LPTSTR pstr = NULL;
						rc.left = _tcstol(strValue.c_str(), &pstr, 10);  ASSERT(pstr);
						rc.top = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr);
						rc.right = _tcstol(pstr + 1, &pstr, 10);  ASSERT(pstr);
						rc.bottom = _tcstol(pstr + 1, &pstr, 10); ASSERT(pstr);
						pManager->SetAlphaFixCorner(rc);
					}
				}
			}
		}

		if( strClass == _T("Global") ) {
			for( CMarkupNode node = root.GetChild() ; node.IsValid(); node = node.GetSibling() ) {
				strClass = node.GetName();
				if( strClass == _T("Image") ) {
					ASSERT(FALSE);	//废弃
				}
				else if( strClass == _T("Font") ) {
					nAttributes = node.GetAttributeCount();
					std::wstring strFontId;
					std::wstring strFontName;
					int size = 12;
					bool bold = false;
					bool underline = false;
					bool italic = false;
					bool isDefault = false;
					for( int i = 0; i < nAttributes; i++ ) {
						strName = node.GetAttributeName(i);
						strValue = node.GetAttributeValue(i);
						if (strName == _T("id"))
						{
							strFontId = strValue;
						}
						else if( strName == _T("name") ) {
							strFontName = strValue;
						}
						else if( strName == _T("size") ) {
							size = _tcstol(strValue.c_str(), &pstr, 10);
						}
						else if( strName == _T("bold") ) {
							bold = (strValue == _T("true"));
						}
						else if( strName == _T("underline") ) {
							underline = (strValue == _T("true"));
						}
						else if( strName == _T("italic") ) {
							italic = (strValue == _T("true"));
						}
						else if( strName == _T("default") ) {
							isDefault = (strValue == _T("true"));
						}
					}
					if( !strFontName.empty() ) {
						GlobalManager::AddFont(strFontId, strFontName, size, bold, underline, italic, isDefault);
					}
				}
				else if( strClass == _T("Class") ) {
					nAttributes = node.GetAttributeCount();
					std::wstring strClassName;
					std::wstring strAttribute;
					for( int i = 0; i < nAttributes; i++ ) {
						strName = node.GetAttributeName(i);
						strValue = node.GetAttributeValue(i);
						if( strName == _T("name") ) {
							strClassName = strValue;
						}
						else if( strName == _T("value") ) {
							strAttribute.append(strValue);
						}
						else if (strName == _T("_value")) {
							strAttribute.append(StringHelper::Printf(L" value=\"%s\"",strValue.c_str()));
						}
						else {
							strAttribute.append(StringHelper::Printf(L" %s=\"%s\"",
								strName.c_str(), strValue.c_str()));
						}
					}
					if( !strClassName.empty() ) {
						StringHelper::TrimLeft(strAttribute);
						GlobalManager::AddClass(strClassName, strAttribute);
					}
				}
				else if( strClass == _T("TextColor") ) {
					nAttributes = node.GetAttributeCount();
					std::wstring strColorName;
					std::wstring strColor;
					for( int i = 0; i < nAttributes; i++ ) {
						strName = node.GetAttributeName(i);
						strValue = node.GetAttributeValue(i);
						if( strName == _T("name") ) {
							strColorName = strValue;
						}
						else if( strName == _T("value") ) {
							strColor = strValue;
						}
					}
					if( !strColorName.empty()) {
						GlobalManager::AddTextColor(strColorName, strColor);
					}
				}
			}
		}
		else if ( strClass == _T("Window") )
		{
			for( CMarkupNode node = root.GetChild() ; node.IsValid(); node = node.GetSibling() ) {
				strClass = node.GetName();
				if( strClass == _T("Class") ) {
					nAttributes = node.GetAttributeCount();
					std::wstring strClassName;
					std::wstring strAttribute;
					for( int i = 0; i < nAttributes; i++ ) {
						strName = node.GetAttributeName(i);
						strValue = node.GetAttributeValue(i);
						if( strName == _T("name") ) {
							strClassName = strValue;
						}
						else if( strName == _T("value") ) {
							strAttribute.append(strValue);
						}
						else if (strName == _T("_value")) {
							strAttribute.append(StringHelper::Printf(L" value=\"%s\"", strValue.c_str()));
						}
						else {
							strAttribute.append(StringHelper::Printf(L" %s=\"%s\"",
								strName.c_str(), strValue.c_str()));
						}
					}
					if( !strClassName.empty() ) {
						ASSERT( GlobalManager::GetClassAttributes(strClassName).empty() );	//窗口中的Class不能与全局的重名
						StringHelper::TrimLeft(strAttribute);
						pManager->AddClass(strClassName, strAttribute);
					}
				}
			}
		}
	}

	for( CMarkupNode node = root.GetChild() ; node.IsValid(); node = node.GetSibling() ) {
		std::wstring strClass = node.GetName();
		if( strClass == _T("Image") || strClass == _T("Font")
			|| strClass == _T("Class") || strClass == _T("TextColor") ) {

		}
		else {
			if (!pUserDefinedBox) {
				return dynamic_cast<Box*>(_Parse(&root, pParent, pManager));
			}
			else {
				ApplyAttributes(node, *pUserDefinedBox);
				_Parse(&node, pUserDefinedBox, pManager);
				return pUserDefinedBox;
			}
		}
	}

	return nullptr;
}

CMarkup* WindowBuilder::GetMarkup()
{
    return &m_xml;
}

void WindowBuilder::GetLastErrorMessage(LPTSTR pstrMessage, SIZE_T cchMax) const
{
    return m_xml.GetLastErrorMessage(pstrMessage, cchMax);
}

void WindowBuilder::GetLastErrorLocation(LPTSTR pstrSource, SIZE_T cchMax) const
{
    return m_xml.GetLastErrorLocation(pstrSource, cchMax);
}

// 先应用样式，再用节点自己的属性覆盖，XML 调整属性顺序不会改变样式优先级。
void WindowBuilder::ApplyAttributes(CMarkupNode& node, Control& control)
{
	const int count = node.GetAttributeCount();
	for (bool style : {true, false}) {
		for (int i = 0; i < count; ++i) {
			const auto* name = node.GetAttributeName(i);
			if ((std::wstring_view(name) == L"class") == style)
				control.SetAttribute(name, node.GetAttributeValue(i));
		}
	}
}

Control* WindowBuilder::_Parse(CMarkupNode* root, Control* parent, Window* window)
{
	Control* first = nullptr;
	auto* container = dynamic_cast<Box*>(parent);
	for (auto node = root->GetChild(); node.IsValid(); node = node.GetSibling()) {
		const std::wstring name = node.GetName();
		if (name == L"Image" || name == L"Font" || name == L"Class" || name == L"TextColor") continue;
		if (name == L"Event" || name == L"BubbledEvent") {
			if (parent) AttachXmlEvent(name == L"BubbledEvent", node, parent);
			continue;
		}
		if (parent && !container) {
			NimLog::Warn("ui.xml.non_container_parent");
			continue;
		}
		if (name == L"Include") {
			wchar_t source[500]{}, countText[16]{};
			if (!container || !node.GetAttributeValue(L"source", source, std::size(source) - 1)) {
				NimLog::Warn("ui.xml.invalid_include");
				continue;
			}
			const long count = node.GetAttributeValue(L"count", countText, std::size(countText) - 1)
				? std::wcstol(countText, nullptr, 10) : 1;
			for (long i = 0; i < count; ++i) {
				WindowBuilder builder;
				builder.Create(source, m_createControlCallback, window, container);
			}
			continue;
		}

		auto control = CreateControlByClass(name);
		if (!control) control.reset(GlobalManager::CreateControl(name));
		if (!control && m_createControlCallback) control.reset(m_createControlCallback(name));
		if (!control) {
			NimLog::Warn("ui.xml.unknown_control");
			continue;
		}
		if (!parent && !dynamic_cast<Box*>(control.get())) {
			NimLog::Error("ui.xml.root_requires_box");
			return nullptr;
		}
		control->SetWindow(window);
		ApplyAttributes(node, *control);
		if (auto* ws = dynamic_cast<WSHost*>(control.get()))
			ws->FinishAttributes();
		if (node.HasChildren()) _Parse(&node, control.get(), window);

		// 加入容器成功后才转交所有权，根节点由创建窗口的调用方接收。
		if (!parent) return control.release();
		if (!container->Add(control.get())) {
			NimLog::Warn("ui.xml.add_failed");
			continue;
		}
		auto* added = control.release();
		if (!first) first = added;
	}
	return first;
}

// 内置标签和扩展标签共用注册表，不再依赖标签长度。
std::unique_ptr<Control> WindowBuilder::CreateControlByClass(const std::wstring& name)
{
	using Factory = std::unique_ptr<Control> (*)();
	static const std::unordered_map<std::wstring_view, Factory> registry{
		{DUI_CTR_BOX, []() -> std::unique_ptr<Control> { return std::make_unique<Box>(); }},
		{DUI_CTR_HBOX, []() -> std::unique_ptr<Control> { return std::make_unique<HBox>(); }},
		{DUI_CTR_VBOX, []() -> std::unique_ptr<Control> { return std::make_unique<VBox>(); }},
		{DUI_CTR_COMBO, []() -> std::unique_ptr<Control> { return std::make_unique<Combo>(); }},
		{DUI_CTR_LABEL, []() -> std::unique_ptr<Control> { return std::make_unique<Label>(); }},
		{DUI_CTR_BUTTON, []() -> std::unique_ptr<Control> { return std::make_unique<Button>(); }},
		{DUI_CTR_OPTION, []() -> std::unique_ptr<Control> { return std::make_unique<Option>(); }},
		{DUI_CTR_SLIDER, []() -> std::unique_ptr<Control> { return std::make_unique<Slider>(); }},
		{DUI_CTR_TABBOX, []() -> std::unique_ptr<Control> { return std::make_unique<TabBox>(); }},
		{DUI_CTR_CONTROL, []() -> std::unique_ptr<Control> { return std::make_unique<Control>(); }},
		{DUI_CTR_TILEBOX, []() -> std::unique_ptr<Control> { return std::make_unique<TileBox>(); }},
		{DUI_CTR_LISTBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ListBox>(new Layout); }},
		{DUI_CTR_PROGRESS, []() -> std::unique_ptr<Control> { return std::make_unique<Progress>(); }},
		{DUI_CTR_RICHEDIT, []() -> std::unique_ptr<Control> { return std::make_unique<RichEdit>(); }},
		{DUI_CTR_CHECKBOX, []() -> std::unique_ptr<Control> { return std::make_unique<CheckBox>(); }},
		{DUI_CTR_TREEVIEW, []() -> std::unique_ptr<Control> { return std::make_unique<TreeView>(); }},
		{DUI_CTR_TREENODE, []() -> std::unique_ptr<Control> { return std::make_unique<TreeNode>(); }},
		{DUI_CTR_HLISTBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ListBox>(new HLayout); }},
		{DUI_CTR_VLISTBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ListBox>(new VLayout); }},
		{DUI_CTR_CHILDBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ChildBox>(); }},
		{DUI_CTR_LABELBOX, []() -> std::unique_ptr<Control> { return std::make_unique<LabelBox>(); }},
		{DUI_CTR_SCROLLBAR, []() -> std::unique_ptr<Control> { return std::make_unique<ScrollBar>(); }},
		{DUI_CTR_BUTTONBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ButtonBox>(); }},
		{DUI_CTR_OPTIONBOX, []() -> std::unique_ptr<Control> { return std::make_unique<OptionBox>(); }},
		{DUI_CTR_NUMBEREDIT, []() -> std::unique_ptr<Control> { return std::make_unique<NumberEdit>(); }},
		{DUI_CTR_TILELISTBOX, []() -> std::unique_ptr<Control> { return std::make_unique<ListBox>(new TileLayout); }},
		{DUI_CTR_CHECKBOXBOX, []() -> std::unique_ptr<Control> { return std::make_unique<CheckBoxBox>(); }},
		{DUI_CTR_VIRTUALLISTBOX, []() -> std::unique_ptr<Control> { return std::make_unique<VirtualListBox>(); }},
		{DUI_CTR_CIRCLEPROGRESS, []() -> std::unique_ptr<Control> { return std::make_unique<CircleProgress>(); }},
		{DUI_CTR_LISTCONTAINERELEMENT, []() -> std::unique_ptr<Control> { return std::make_unique<ListContainerElement>(); }},
		{L"WSCheck", []() -> std::unique_ptr<Control> { return std::make_unique<WSCheck>(); }},
		{L"WSRadio", []() -> std::unique_ptr<Control> { return std::make_unique<WSRadio>(); }},
		{L"WSToolbar", []() -> std::unique_ptr<Control> { return std::make_unique<WSToolbar>(); }},
		{L"WSSelect", []() -> std::unique_ptr<Control> { return std::make_unique<WSSelect>(); }},
		{L"WSEdit", []() -> std::unique_ptr<Control> { return std::make_unique<WSEdit>(); }},
		{L"WSViewport", []() -> std::unique_ptr<Control> { return std::make_unique<WSViewport>(); }},
		{L"WSDate", []() -> std::unique_ptr<Control> { return std::make_unique<WSDate>(); }},
		{L"WSGrid", []() -> std::unique_ptr<Control> { return std::make_unique<WSGrid>(); }},
		{L"WSVisual", []() -> std::unique_ptr<Control> { return std::make_unique<WSVisual>(); }},
	};
	const auto it = registry.find(name);
	if (it != registry.end())
		return it->second();

	// 原控件走原生工厂，扩展控件由 WSHost 承载，其他标签留给应用注册。
	if (name.rfind(L"WS", 0) == 0) {
		if (auto widget = WSWidget::Create(name))
			return std::make_unique<WSHost>(std::move(widget));
	}
	return nullptr;
}

void WindowBuilder::AttachXmlEvent(bool bBubbled, CMarkupNode& node, Control* pParent)
{
	auto nAttributes = node.GetAttributeCount();
	std::wstring strType;
	std::wstring strReceiver;
	std::wstring strApplyAttribute;
	std::wstring strName;
	std::wstring strValue;
	for( int i = 0; i < nAttributes; i++ ) {
		strName = node.GetAttributeName(i);
		strValue = node.GetAttributeValue(i);
		ASSERT(i != 0 || strName == _T("type"));
		ASSERT(i != 1 || strName == _T("receiver"));
		ASSERT(i != 2 || strName == _T("applyattribute"));
		if( strName == _T("type") ) {
			strType = strValue;
		}
		else if( strName == _T("receiver") ) {
			strReceiver = strValue;
		}
		else if( strName == _T("applyattribute") ) {
			strApplyAttribute = strValue;
		}
	}

	auto typeList = StringHelper::Split(strType, L" ");
	auto receiverList = StringHelper::Split(strReceiver, L" ");
	for (auto itType = typeList.begin(); itType != typeList.end(); itType++) {
		for (auto itReceiver = receiverList.begin(); itReceiver != receiverList.end(); itReceiver++) {
			EventType eventType = StringToEnum(*itType);
			auto callback = nbase::Bind(&Control::OnApplyAttributeList, pParent, *itReceiver, strApplyAttribute, std::placeholders::_1);
			if (bBubbled == false) {
				pParent->AttachXmlEvent(eventType, callback);
			}
			else {
				if (Box* tmpParent = dynamic_cast<Box*>(pParent)) {
					tmpParent->AttachXmlBubbledEvent(eventType, callback);
				}
				else {
					ASSERT(FALSE);
				}

			}
		}
	}
}

} // namespace ui
