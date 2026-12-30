#pragma once
#include "duilib/Portable/Desktop.h"
#include "duilib/Widgets/WSApplication.h"
#include "duilib/Platform/RenderTarget.h"
#include "runtime/Dispatcher.h"
#include <xcb/xcb.h>
#include <xkbcommon/xkbcommon-x11.h>
#ifdef NIM_XIM
#include <xcb-imdkit/imclient.h>
#endif

class WSWindowSurface;
class WSAccessibleLinux;
class NimX11Window final : private WSRenderTarget
{
  public:
    NimX11Window(NimDispatcher& dispatcher, NimScene& scene);
    ~NimX11Window() override;
    NimX11Window(const NimX11Window&) = delete;
    NimX11Window& operator=(const NimX11Window&) = delete;
    void Show(const std::wstring& title);
    void Create(const std::wstring& title, uintptr_t owner, bool modal);
    void Map();
    void Activate();
    void SetVisible(bool visible);
    void PlacePopup(int x, int y, bool passive);
    void RequestClose();
    void Block(bool value);
    bool Service();
    bool Alive() const
    {
        return id_ && !closed_;
    }
    uintptr_t Handle() const
    {
        return id_;
    }
    WSScreen Screen() const;
    NimRect ClientPixels() const;
    std::function<void()> onClosed;

  private:
    NimDispatcher& dispatcher_;
    NimScene& scene_;
    uint8_t capturedButton_ = 0;
    std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection_;
    xcb_screen_t* screen_ = nullptr;
    xcb_window_t id_ = 0;
    xcb_atom_t protocols_{}, close_{}, clipboard_{}, utf8_{}, targets_{}, selection_{};
    int screenIndex_ = 0, fd_ = -1, w_ = 0, h_ = 0;
    double scale_ = 1, fixedScale_ = 0;
    WSScreen display_;
    std::vector<WSScreen> monitors_;
    void UpdateMonitor(bool reload);
    void UpdateLimits();
    std::unique_ptr<WSWindowSurface> surface_;
    std::unique_ptr<WSWindowSurface> candidate_;
    std::unique_ptr<WSWindowSurface> pending_;
    bool managed_ = false;
    bool popup_ = false, passive_ = false;
    int blocked_ = 0;
    bool active_ = false, maximized_ = false, closed_ = false;
    int rootX_ = 0, rootY_ = 0;
#ifdef NIM_ENABLE_ACCESSIBILITY
    std::shared_ptr<WSAccessibleLinux> accessibility_;
    std::wstring accessibleTitle_;
    int clientX_ = 0, clientY_ = 0;
    void UpdateScreenOrigin();
#endif
    uint32_t lastClick_ = 0;
    int lastX_ = 0, lastY_ = 0;
    xcb_cursor_t cursors_[3]{};
    int cursor_ = -1;
    std::string copied_;
    uint64_t pasteFocus_ = 0;
    xkb_context* context_ = nullptr;
    xkb_keymap* map_ = nullptr;
    xkb_state* state_ = nullptr;
#ifdef NIM_XIM
    xcb_xim_t* xim_ = nullptr;
    xcb_xic_t ic_ = 0;
    xcb_xim_im_callback callbacks_{};
#endif
    xcb_connection_t* Connection() const
    {
        return connection_.get();
    }
    xcb_atom_t Atom(const char* name) const;
    void Request(const char* type, uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0, uint32_t e = 0);
    void ConfigureWindow(const std::wstring& title);
    void EnableDrops();
    bool DragEvent(const xcb_client_message_event_t& event);
    void DropData(const xcb_selection_notify_event_t& event);
    void ReplyDrag(bool done, bool accepted);
    xcb_window_t dragSource_ = 0;
    xcb_atom_t dragEnter_{}, dragLeave_{}, dragPosition_{}, dragDrop_{}, dragSelection_{}, uriList_{},
        dropData_{};
    std::weak_ptr<WSWidget> dropTarget_;
    int dropX_ = 0, dropY_ = 0;
    bool supportsFiles_ = false;
    std::unique_ptr<WSWindowSurface> CreateCanvas(WSRenderer::Backend backend);
    bool PrepareRenderer(WSRenderer::Backend backend) override;
    void FinishRenderer(bool accept) noexcept override;
    void BindWindowEvents();
    void Maximize();
    int LogicalCoordinate(int pixel) const;
    void PointerButton(const xcb_button_press_event_t& event, bool pressed);
    void ArrangeClient();
    void InitInput();
    void ReleaseInput();
    void FocusInput();
    void Keyboard(xcb_key_press_event_t& event, bool forwarded);
    void Copy(const std::wstring& text);
    void Reply(xcb_selection_request_event_t& request);
    void Paste(xcb_selection_notify_event_t& event);
    bool Frame();
    bool tickPending_ = false;
    NimRect lastCaret_{};
    bool lastEditing_ = false;
    std::shared_ptr<int> lifetime_ = std::make_shared<int>(0);
    void Event(xcb_generic_event_t& event);
};
