#pragma once
#include "WSWidget.h"

// 文本位置使用本机宽字符索引，移动和删除都避开 UTF-16 代理对和常用组合符。
struct WS_UI_API WSTextCursor
{
    size_t caret = 0, anchor = 0;
    size_t First() const
    {
        return (std::min)(caret, anchor);
    }
    size_t Last() const
    {
        return (std::max)(caret, anchor);
    }
    void Move(size_t at, bool extend = false);
    void SelectAll(size_t size);
    static size_t Previous(std::wstring_view text, size_t position);
    static size_t Next(std::wstring_view text, size_t position);
};

class WSUndoStack;

class WS_UI_API WSTextDocument final
{
  public:
    WSTextDocument();
    ~WSTextDocument();
    WSTextDocument(const WSTextDocument&) = delete;
    WSTextDocument& operator=(const WSTextDocument&) = delete;
    WSTextCursor cursor;
    void Reset(size_t position = 0);
    bool Replace(std::wstring& text, const std::wstring& insert, size_t limit);
    bool Restore(std::wstring& text, bool redo);
    bool Edit(std::wstring& text, const WSInput& input, size_t limit,
              const std::function<void(const std::wstring&)>& copy = {});

  private:
    std::unique_ptr<WSUndoStack> history_;
};

class WS_UI_API WSTextLayout final
{
  public:
    WSTextLayout();
    ~WSTextLayout();
    WSTextLayout(const WSTextLayout&) = delete;
    WSTextLayout& operator=(const WSTextLayout&) = delete;
    NimRect Draw(NimCanvas& canvas, NimRect field, const std::wstring& text, const WSTextCursor& cursor,
                 const WSTheme& theme, bool focused, uint32_t color);
    size_t Hit(int x) const;
    int ScreenX(size_t position) const;
    static int Advance(wchar_t ch, int column);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class WS_UI_API WSInputMethod final
{
  public:
    static NimRect Caret(const WSWidget& widget);
    static std::wstring Normalize(const std::wstring& value, bool multiline);
};
