#include "StdAfx.h"
#include "core/NimLog.h"
#include "duilib/Portable/Renderer.h"
#include "duilib/Platform/Win32/WSWinRenderTarget.h"
#include <bcrypt.h>
#include <filesystem>
#include <zmouse.h>
#include <shlwapi.h>
#include "Utils/UnZip.h"

namespace ui
{

std::wstring GlobalManager::m_pStrResourcePath;
std::vector<Window*> GlobalManager::m_aPreMessages;
std::map<std::wstring, std::unique_ptr<WindowBuilder>> GlobalManager::m_builderMap;
CreateControlCallback GlobalManager::m_createControlCallback;

GlobalManager::MapStringToImagePtr GlobalManager::m_mImageHash;
std::map<std::wstring, DWORD> GlobalManager::m_mapTextColor;
std::map<std::wstring, std::wstring> GlobalManager::m_mGlobalClass;
// 字体缓存只拥有自己创建的句柄，删除或清空缓存时一并释放。
void GlobalManager::FontDeleter::operator()(TFontInfo* font) const noexcept
{
	if (font->hFont) ::DeleteObject(font->hFont);
	delete font;
}

std::map<std::wstring, GlobalManager::FontPtr> GlobalManager::m_mCustomFonts;
std::map<std::pair<std::wstring, UINT>, GlobalManager::FontPtr> GlobalManager::scaledFonts_;
std::map<std::wstring, int> GlobalManager::logicalFontSizes_;
std::wstring GlobalManager::m_sDefaultFontId;

short GlobalManager::m_H = 180;
short GlobalManager::m_S = 100;
short GlobalManager::m_L = 100;

std::wstring GlobalManager::m_strDefaultFontName;
std::wstring GlobalManager::m_strDefaultDisabledColor = L"textdefaultdisablecolor";
std::wstring GlobalManager::m_strDefaultFontColor = L"textdefaultcolor";
DWORD GlobalManager::m_dwDefaultLinkFontColor = 0xFF0000FF;
DWORD GlobalManager::m_dwDefaultLinkHoverFontColor = 0xFFD3215F;
DWORD GlobalManager::m_dwDefaultSelectedBkColor = 0xFFBAE4FF;

std::unique_ptr<IRenderFactory> GlobalManager::m_renderFactory;

static ULONG_PTR g_gdiplusToken;
static Gdiplus::GdiplusStartupInput g_gdiplusStartupInput;
static HZIP g_hzip = nullptr;
static bool g_embedded = false;

void GlobalManager::Startup(const std::wstring& strResourcePath, const CreateControlCallback& callback, bool bAdaptDpi, const std::wstring& theme, const std::wstring& language)
{
	WSRenderer::Start();
	m_renderFactory = std::make_unique<WSWinRenderFactory>();
	GlobalManager::SetResourcePath(strResourcePath + theme);
	m_createControlCallback = callback;

	// 适配DPI
	if (bAdaptDpi) {
		DpiManager::GetInstance()->SetAdaptDPI();
		DpiManager::GetInstance()->SetScale(DpiManager::GetMainMonitorDPI());
	}

	// 解析全局资源信息
	LoadGlobalResource();

	// 加载多语言文件，如果使用了资源压缩包则从内存中加载语言文件
	if (g_hzip) {
		HGLOBAL hGlobal = GetData(strResourcePath + language + L"\\gdstrings.ini");
		if (hGlobal) {
			ui::MutiLanSupport::GetInstance()->LoadStringTable(hGlobal);
			GlobalFree(hGlobal);
		}
	}
	else {
		MutiLanSupport::GetInstance()->LoadStringTable(strResourcePath + language + L"\\gdstrings.ini");
	}

	GdiplusStartup(&g_gdiplusToken, &g_gdiplusStartupInput, NULL);
	// Boot Windows Common Controls (for the ToolTip control)
	::InitCommonControls();
}

void GlobalManager::Shutdown()
{
	m_builderMap.clear();
	g_embedded = false;
	if (g_hzip)
	{
		CloseZip(g_hzip);
		g_hzip = NULL;
	}
	m_renderFactory.reset();
	RemoveAllFonts();
	Gdiplus::GdiplusShutdown(g_gdiplusToken);
}

std::wstring GlobalManager::GetCurrentPath()
{
	TCHAR tszModule[MAX_PATH + 1] = { 0 };
	::GetCurrentDirectory(MAX_PATH, tszModule);
	return tszModule;
}

std::wstring GlobalManager::GetResourcePath()
{
	return m_pStrResourcePath;
}

void GlobalManager::SetCurrentPath(const std::wstring& strPath)
{
	::SetCurrentDirectory(strPath.c_str());
}

void GlobalManager::SetResourcePath(const std::wstring& strPath)
{
	m_pStrResourcePath = strPath;
	if (m_pStrResourcePath.empty()) return;
	TCHAR cEnd = m_pStrResourcePath.at(m_pStrResourcePath.length() - 1);
	if (cEnd != _T('\\') && cEnd != _T('/')) m_pStrResourcePath += _T('\\');
}

void GlobalManager::LoadGlobalResource()
{
	ui::WindowBuilder dialog_builder;
	ui::Window paint_manager;
	dialog_builder.Create(L"global.xml", CreateControlCallback(), &paint_manager);
}

void GlobalManager::ReloadSkin(const std::wstring& resourcePath)
{
	RemoveAllFonts();
	RemoveAllTextColors();
	RemoveAllClasss();
	RemoveAllImages();

	SetResourcePath(resourcePath);
	LoadGlobalResource();

	for (auto it = m_aPreMessages.begin(); it != m_aPreMessages.end(); it++) {
		(*it)->GetRoot()->Invalidate();
	}
}

ui::IRenderFactory* GlobalManager::GetRenderFactory()
{
	return m_renderFactory.get();
}

std::unique_ptr<ui::IRenderContext> GlobalManager::CreateRenderContext()
{
	std::unique_ptr<ui::IRenderContext> p;
	p.reset(m_renderFactory->CreateRenderContext());
	return p;
}

std::unique_ptr<ui::IPen> GlobalManager::CreatePen(DWORD color, int width /*= 1*/)
{
	std::unique_ptr<ui::IPen> p;
	p.reset(m_renderFactory->CreatePen(color, width));
	return p;
}

std::unique_ptr<ui::IBrush> GlobalManager::CreateBrush(DWORD color)
{
	std::unique_ptr<ui::IBrush> p;
	p.reset(m_renderFactory->CreateBrush(color));
	return p;
}

std::unique_ptr<ui::IMatrix> GlobalManager::CreateMatrix()
{
	std::unique_ptr<ui::IMatrix> p;
	p.reset(m_renderFactory->CreateMatrix());
	return p;
}

std::unique_ptr<ui::IPath> GlobalManager::CreatePath()
{
	std::unique_ptr<ui::IPath> p;
	p.reset(m_renderFactory->CreatePath());
	return p;
}

void GlobalManager::AddClass(const std::wstring& strClassName, const std::wstring& strControlAttrList)
{
	ASSERT(!strClassName.empty());
	ASSERT(!strControlAttrList.empty());
	m_mGlobalClass[strClassName] = strControlAttrList;
}

std::wstring GlobalManager::GetClassAttributes(const std::wstring& strClassName)
{
	auto it = m_mGlobalClass.find(strClassName);
	if (it != m_mGlobalClass.end()) {
		return it->second;
	}

	return L"";
}

void GlobalManager::RemoveAllClasss()
{
	m_mGlobalClass.clear();
}

void GlobalManager::AddTextColor(const std::wstring& strName, const std::wstring& strValue)
{
	std::wstring strColor = strValue.substr(1);
	LPTSTR pstr = NULL;
	DWORD dwBackColor = _tcstoul(strColor.c_str(), &pstr, 16);

	m_mapTextColor[strName] = dwBackColor;
}

DWORD GlobalManager::GetTextColor(const std::wstring& strName)
{
	// 必须在global.xml中提前定义到颜色值
	ASSERT(m_mapTextColor[strName] != 0);
	return m_mapTextColor[strName];
}

void GlobalManager::RemoveAllTextColors()
{
	m_mapTextColor.clear();
}

std::shared_ptr<ImageInfo> GlobalManager::IsImageCached(const std::wstring& strImagePath)
{
	std::wstring imageFullPath = StringHelper::ReparsePath(strImagePath);
	std::shared_ptr<ImageInfo> sharedImage;
	auto it = m_mImageHash.find(imageFullPath);
	if (it != m_mImageHash.end()) {
		sharedImage = it->second.lock();
	}

	return sharedImage;
}

std::shared_ptr<ImageInfo> GlobalManager::AddImageCached(const std::shared_ptr<ImageInfo>& sharedImage)
{
	ASSERT(m_mImageHash[sharedImage->sImageFullPath].expired() == true);
	m_mImageHash[sharedImage->sImageFullPath] = sharedImage;
	sharedImage->SetCached(true);
	return sharedImage;
}

void GlobalManager::RemoveFromImageCache(const std::wstring& imageFullPath)
{
	auto it = m_mImageHash.find(imageFullPath);
	if (it != m_mImageHash.end()) {
		m_mImageHash.erase(it);
	}
	else {
		ASSERT(FALSE);
	}
}

void GlobalManager::OnImageInfoDestroy(ImageInfo* pImageInfo)
{
	ASSERT(pImageInfo);
	if (pImageInfo && pImageInfo->IsCached()) {
		if (!pImageInfo->sImageFullPath.empty()) {
			GlobalManager::RemoveFromImageCache(pImageInfo->sImageFullPath);
		}
	}
	delete pImageInfo;
}

std::shared_ptr<ImageInfo> GlobalManager::GetImage(const std::wstring& bitmap)
{
	std::wstring imageFullPath = StringHelper::ReparsePath(bitmap);
	if (IsUseZip())
	{
		imageFullPath = GetZipFilePath(imageFullPath);
	}
	std::shared_ptr<ImageInfo> sharedImage;
	auto it = m_mImageHash.find(imageFullPath);
	if (it == m_mImageHash.end()) {
		std::unique_ptr<ImageInfo> data;
		if (IsUseZip())
		{
			data = ImageInfo::LoadImage(GetData(imageFullPath), imageFullPath);
		}
		if (!data && !IsEmbedded())
		{
			data = ImageInfo::LoadImage(imageFullPath);
		}
		if (!data) return sharedImage;
		sharedImage.reset(data.release(), &OnImageInfoDestroy);
		m_mImageHash[imageFullPath] = sharedImage;
		sharedImage->SetCached(true);
	}
	else {
		sharedImage = it->second.lock();
	}

	return sharedImage;
}

std::wstring GlobalManager::GetDefaultFontName()
{
	return m_strDefaultFontName;
}

void GlobalManager::RemoveAllImages()
{
	for (auto it = m_aPreMessages.begin(); it != m_aPreMessages.end(); it++) {
		(*it)->GetRoot()->ClearImageCache();
	}

	m_mImageHash.clear();
}

HFONT GlobalManager::AddFont(const std::wstring& strFontId, const std::wstring& strFontName, int nSize, bool bBold, bool bUnderline, bool bItalic, bool bDefault)
{
	std::wstring strNewFontId = strFontId;
	if (strNewFontId.empty())
	{
		auto index = m_mCustomFonts.size();
		do {
			strNewFontId = std::to_wstring(index++);
		} while (m_mCustomFonts.count(strNewFontId));
	}

	auto iter = m_mCustomFonts.find(strNewFontId);
	if (iter != m_mCustomFonts.end()) {
		if (bDefault) m_sDefaultFontId = strNewFontId;
		NimLog::Warn("ui.font.duplicate_id");
		return iter->second->hFont;
	}

	static bool bOsOverXp = IsWindowsVistaOrGreater();
	std::wstring fontName = strFontName;
	if (fontName == L"system") {
		fontName = bOsOverXp ? L"微软雅黑" : L"新宋体";
	}

	LOGFONT lf = { 0 };
	::GetObject(::GetStockObject(DEFAULT_GUI_FONT), sizeof(LOGFONT), &lf);
	if (fontName.size() >= LF_FACESIZE) {
		NimLog::Warn("ui.font.name_too_long");
		return nullptr;
	}
	_tcscpy_s(lf.lfFaceName, fontName.c_str());
	lf.lfCharSet = DEFAULT_CHARSET;
	const int logicalSize = nSize;
    lf.lfHeight = -DpiManager::GetInstance()->ScaleInt(nSize);
	if (bBold) lf.lfWeight += FW_BOLD;
	if (bUnderline) lf.lfUnderline = TRUE;
	if (bItalic) lf.lfItalic = TRUE;
	FontPtr pFontInfo(new TFontInfo{});
	HFONT hFont = pFontInfo->hFont = ::CreateFontIndirect(&lf);
	if (!hFont) {
		NimLog::Error("ui.font.create_failed");
		return nullptr;
	}
	pFontInfo->sFontName = fontName;
	pFontInfo->iSize = nSize;
	pFontInfo->bBold = bBold;
	pFontInfo->bUnderline = bUnderline;
	pFontInfo->bItalic = bItalic;
	::ZeroMemory(&pFontInfo->tm, sizeof(pFontInfo->tm));

	m_mCustomFonts.emplace(strNewFontId, std::move(pFontInfo));
    logicalFontSizes_[strNewFontId] = logicalSize;

	if (bDefault || m_sDefaultFontId.empty()) m_sDefaultFontId = strNewFontId;

	return hFont;
}

TFontInfo* GlobalManager::GetTFontInfo(const std::wstring& strFontId)
{
    auto it = m_mCustomFonts.find(strFontId.empty() ? m_sDefaultFontId : strFontId);
    if (it == m_mCustomFonts.end())
    {
        it = m_mCustomFonts.find(m_sDefaultFontId);
    }
    if (it == m_mCustomFonts.end())
    {
        static TFontInfo fallback{};
        fallback.hFont = static_cast<HFONT>(::GetStockObject(DEFAULT_GUI_FONT));
        return &fallback;
    }
    // 同一字体在不同屏幕分别缓存。不能为了一个窗口缩放就替换其他窗口的字体。
    auto* original = it->second.get();
    const UINT scale = DpiManager::GetInstance()->GetScale();
    const int size = ::MulDiv(logicalFontSizes_.at(it->first), scale, 100);
    if (size == original->iSize)
    {
        return original;
    }
    auto key = std::make_pair(it->first, scale);
    auto cached = scaledFonts_.find(key);
    if (cached != scaledFonts_.end())
    {
        return cached->second.get();
    }
    LOGFONT font{};
    if (!::GetObject(original->hFont, sizeof(font), &font))
    {
        return original;
    }
    font.lfHeight = -size;
    FontPtr copy(new TFontInfo(*original));
    copy->hFont = ::CreateFontIndirect(&font);
    if (!copy->hFont)
    {
        return original;
    }
    copy->iSize = size;
    copy->tm = {};
    return scaledFonts_.emplace(std::move(key), std::move(copy)).first->second.get();
}

HFONT GlobalManager::GetFont(const std::wstring& strFontId)
{
	TFontInfo* pFontInfo = GetTFontInfo(strFontId);
	if (pFontInfo)
		return pFontInfo->hFont;
	return nullptr;
}

HFONT GlobalManager::GetFont(const std::wstring& strFontName, int nSize, bool bBold, bool bUnderline, bool bItalic)
{
	for (const auto& entry : m_mCustomFonts) {
		auto* pFontInfo = entry.second.get();
		if (pFontInfo->sFontName == strFontName && pFontInfo->iSize == nSize &&
			pFontInfo->bBold == bBold && pFontInfo->bUnderline == bUnderline && pFontInfo->bItalic == bItalic)
			return pFontInfo->hFont;
	}
	return NULL;
}

TFontInfo* GlobalManager::GetFontInfo(const std::wstring& strFontId, HDC hDcPaint)
{
	TFontInfo* pFontInfo = GetTFontInfo(strFontId);
	if (pFontInfo->tm.tmHeight == 0) {
		HFONT hOldFont = (HFONT) ::SelectObject(hDcPaint, pFontInfo->hFont);
		::GetTextMetrics(hDcPaint, &pFontInfo->tm);
		::SelectObject(hDcPaint, hOldFont);
	}
	return pFontInfo;
}

TFontInfo* GlobalManager::GetFontInfo(HFONT hFont, HDC hDcPaint)
{
    for (const auto& item : scaledFonts_)
    {
        auto* info = item.second.get();
        if (info->hFont == hFont)
        {
            if (!info->tm.tmHeight)
            {
                auto previous = ::SelectObject(hDcPaint, hFont);
                ::GetTextMetrics(hDcPaint, &info->tm);
                ::SelectObject(hDcPaint, previous);
            }
            return info;
        }
    }

	for (const auto& entry : m_mCustomFonts) {
		auto* pFontInfo = entry.second.get();
		if (pFontInfo->hFont == hFont) {
			if (pFontInfo->tm.tmHeight == 0) {
				HFONT hOldFont = (HFONT) ::SelectObject(hDcPaint, pFontInfo->hFont);
				::GetTextMetrics(hDcPaint, &pFontInfo->tm);
				::SelectObject(hDcPaint, hOldFont);
			}
			return pFontInfo;
		}
	}

	ASSERT(FALSE);
	return NULL;
}

bool GlobalManager::FindFont(HFONT hFont)
{
    for (const auto& item : scaledFonts_)
    {
        if (item.second->hFont == hFont)
        {
            return true;
        }
    }
	for (const auto& entry : m_mCustomFonts) {
		auto* pFontInfo = entry.second.get();
		if (pFontInfo->hFont == hFont)
			return true;
	}
	return false;
}

bool GlobalManager::FindFont(const std::wstring& strFontName, int nSize, bool bBold, bool bUnderline, bool bItalic)
{
	for (const auto& entry : m_mCustomFonts) {
		auto* pFontInfo = entry.second.get();
		if (pFontInfo->sFontName == strFontName && pFontInfo->iSize == nSize &&
			pFontInfo->bBold == bBold && pFontInfo->bUnderline == bUnderline && pFontInfo->bItalic == bItalic)
			return true;
	}
	return false;
}

bool GlobalManager::RemoveFontAt(const std::wstring& strFontId)
{
	if (!m_mCustomFonts.erase(strFontId))
    {
        return false;
    }
    logicalFontSizes_.erase(strFontId);
    auto it = scaledFonts_.lower_bound({strFontId, 0});
    while (it != scaledFonts_.end() && it->first.first == strFontId)
    {
        it = scaledFonts_.erase(it);
    }
	if (m_sDefaultFontId == strFontId)
		m_sDefaultFontId = m_mCustomFonts.empty() ? L"" : m_mCustomFonts.begin()->first;
	return true;
}

void GlobalManager::RemoveAllFonts()
{
    scaledFonts_.clear();
    logicalFontSizes_.clear();
	m_mCustomFonts.clear();
	m_sDefaultFontId.clear();
}

std::wstring GlobalManager::GetDefaultDisabledTextColor()
{
	return m_strDefaultDisabledColor;
}

void GlobalManager::SetDefaultDisabledTextColor(const std::wstring& strColor)
{
	m_strDefaultDisabledColor = strColor;
}

std::wstring GlobalManager::GetDefaultTextColor()
{
	return m_strDefaultFontColor;
}

void GlobalManager::SetDefaultTextColor(const std::wstring& strColor)
{
	m_strDefaultFontColor = strColor;
}

DWORD GlobalManager::GetDefaultLinkFontColor()
{
	return m_dwDefaultLinkFontColor;
}

void GlobalManager::SetDefaultLinkFontColor(DWORD strColor)
{
	m_dwDefaultLinkFontColor = strColor;
}

DWORD GlobalManager::GetDefaultLinkHoverFontColor()
{
	return m_dwDefaultLinkHoverFontColor;
}

void GlobalManager::SetDefaultLinkHoverFontColor(DWORD dwColor)
{
	m_dwDefaultLinkHoverFontColor = dwColor;
}

DWORD GlobalManager::GetDefaultSelectedBkColor()
{
	return m_dwDefaultSelectedBkColor;
}

void GlobalManager::SetDefaultSelectedBkColor(DWORD dwColor)
{
	m_dwDefaultSelectedBkColor = dwColor;
}

Box* GlobalManager::CreateBox(const std::wstring& strXmlPath, CreateControlCallback callback)
{
	WindowBuilder builder;
	Box* box = builder.Create(strXmlPath.c_str(), callback);
	ASSERT(box);

	return box;
}

Box* GlobalManager::CreateBoxWithCache(const std::wstring& strXmlPath, CreateControlCallback callback)
{
	Box* box = nullptr;
	auto it = m_builderMap.find(strXmlPath);
	if (it == m_builderMap.end()) {
		WindowBuilder* builder = new WindowBuilder();
		box = builder->Create(strXmlPath.c_str(), callback);
		if (box) {
			m_builderMap[strXmlPath].reset(builder);
		}
		else {
			ASSERT(FALSE);
		}
	}
	else {
		box = it->second->Create(callback);
	}

	return box;
}

void GlobalManager::FillBox(Box* pUserDefinedBox, const std::wstring& strXmlPath, CreateControlCallback callback)
{
	WindowBuilder winBuilder;
	Box* box = winBuilder.Create(strXmlPath.c_str(), callback, pUserDefinedBox->GetWindow(), nullptr, pUserDefinedBox);
	ASSERT(box);

	return;
}

void GlobalManager::FillBoxWithCache(Box* pUserDefinedBox, const std::wstring& strXmlPath, CreateControlCallback callback)
{
	Box* box = nullptr;
	auto it = m_builderMap.find(strXmlPath);
	if (it == m_builderMap.end()) {
		WindowBuilder* winBuilder = new WindowBuilder();
		box = winBuilder->Create(strXmlPath.c_str(), callback, pUserDefinedBox->GetWindow(), nullptr, pUserDefinedBox);
		if (box) {
			m_builderMap[strXmlPath].reset(winBuilder);
		}
		else {
			ASSERT(FALSE);
		}
	}
	else {
		box = it->second->Create(callback, pUserDefinedBox->GetWindow(), nullptr, pUserDefinedBox);
	}

	return;
}

Control* GlobalManager::CreateControl(const std::wstring& strControlName)
{
	if (m_createControlCallback) {
		return m_createControlCallback(strControlName);
	}

	return nullptr;
}

bool GlobalManager::IsUseZip()
{
	return g_hzip != NULL;
}

bool GlobalManager::IsEmbedded()
{
	return g_embedded;
}

// 先校验整个压缩数据，再交给解压器。校验失败时让宿主终止初始化。
bool GlobalManager::OpenEmbeddedResources(const unsigned char* bytes, size_t size,
                                          const std::array<unsigned char, 32>& sha256)
{
	if (!bytes || size == 0 || size > MAXDWORD || g_hzip) return false;
	BCRYPT_ALG_HANDLE algorithm = nullptr;
	if (::BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) {
		NimLog::Error("ui.resources.sha256_unavailable");
		return false;
	}
	std::array<unsigned char, 32> actual{};
	// CNG 和旧版解压接口使用可写指针声明，实际只读取编译进程序的字节。
	auto* buffer = const_cast<unsigned char*>(bytes);
	const auto length = static_cast<ULONG>(size);
	const auto status = ::BCryptHash(algorithm, nullptr, 0, buffer, length, actual.data(),
	                                 static_cast<ULONG>(actual.size()));
	::BCryptCloseAlgorithmProvider(algorithm, 0);
	if (status < 0 || actual != sha256) {
		NimLog::Error("ui.resources.digest_mismatch");
		return false;
	}

	g_hzip = OpenZip(buffer, length, nullptr);
	g_embedded = g_hzip != nullptr;
	if (!g_embedded) NimLog::Error("ui.resources.archive_invalid");
	return g_embedded;
}

bool GlobalManager::OpenResZip(LPCTSTR resource_name, LPCTSTR resource_type, const std::string& password)
{
	if (IsEmbedded()) return false;
	const auto res = ::FindResource(nullptr, resource_name, resource_type);
	if (!res) return false;
	const auto handle = ::LoadResource(nullptr, res);
	const auto size = ::SizeofResource(nullptr, res);
	auto* bytes = handle ? ::LockResource(handle) : nullptr;
	if (!bytes || !size) return false;
	auto zip = OpenZip(bytes, size, password.c_str());
	if (!zip) return false;
	if (g_hzip) CloseZip(g_hzip);
	g_hzip = zip;
	return true;
}

bool GlobalManager::OpenResZip(const std::wstring& path, const std::string& password)
{
	if (IsEmbedded()) return false;
	auto zip = OpenZip(path.c_str(), password.c_str());
	if (!zip) return false;
	if (g_hzip) CloseZip(g_hzip);
	g_hzip = zip;
	return true;
}

// 按实际长度读取，避免将分配器补齐的尾部字节当成 XML 内容。
bool GlobalManager::ReadZipEntry(const std::wstring& path, std::vector<BYTE>& bytes, size_t limit)
{
	bytes.clear();
	if (!g_hzip) return false;
	const auto key = GetZipFilePath(path);
	if (key.empty()) return false;
	ZIPENTRY entry{};
	int index = -1;
	if (FindZipItem(g_hzip, key.c_str(), true, &index, &entry) != ZR_OK ||
	    index < 0 || entry.unc_size <= 0 || static_cast<size_t>(entry.unc_size) > limit)
		return false;
	bytes.resize(static_cast<size_t>(entry.unc_size));
	if (UnzipItem(g_hzip, index, bytes.data(), static_cast<unsigned int>(bytes.size())) != ZR_OK) {
		bytes.clear();
		return false;
	}
	return true;
}

HGLOBAL GlobalManager::GetData(const std::wstring& path)
{
	std::vector<BYTE> bytes;
	if (!ReadZipEntry(path, bytes, MAXDWORD)) return nullptr;
	auto handle = ::GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes.size());
	if (!handle) return nullptr;
	auto* buffer = ::GlobalLock(handle);
	if (!buffer) {
		::GlobalFree(handle);
		return nullptr;
	}
	std::memcpy(buffer, bytes.data(), bytes.size());
	::GlobalUnlock(handle);
	return handle;
}

std::wstring GlobalManager::GetZipFilePath(const std::wstring& path)
{
	const auto key = std::filesystem::path(path).lexically_normal().generic_wstring();
	if (key.empty() || key == L".." || key.compare(0, 3, L"../") == 0) return {};
	// 上游 ZIP 接口的文件名缓冲区按 UTF-8 字节数限制。
	const auto length = ::WideCharToMultiByte(CP_UTF8, 0, key.c_str(), -1, nullptr, 0, nullptr, nullptr);
	if (length <= 1 || length > MAX_PATH) return {};
	return key;
}

bool GlobalManager::ImageCacheKeyCompare::operator()(const std::wstring& key1, const std::wstring& key2) const
{
	int nLen1 = (int)key1.length();
	int nLen2 = (int)key2.length();
	if (nLen1 != nLen2)
		return nLen1 < nLen2;

	LPCWSTR pStr1Begin = key1.c_str();
	LPCWSTR pStr2Begin = key2.c_str();
	LPCWSTR pStr1End = pStr1Begin + nLen1;
	LPCWSTR pStr2End = pStr2Begin + nLen2;

	// 逆向比较
	while (--pStr1End >= pStr1Begin && --pStr2End >= pStr2Begin && *pStr1End == *pStr2End);

	// 两个串都已经比光了，那么肯定相等，返回false
	if (pStr1End < pStr1Begin) {
		return false;
	}
	return *pStr1End < *pStr2End;
}

} // namespace ui
