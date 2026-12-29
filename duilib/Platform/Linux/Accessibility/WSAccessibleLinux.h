#pragma once
#ifdef NIM_ENABLE_ACCESSIBILITY
#include "duilib/Accessibility/WSAccessibility.h"
#include "duilib/Portable/Scene.h"
#include "runtime/Dispatcher.h"
#include <gio/gio.h>
#include <future>

class WSAccessibleLinux final : public WSAccessibleProvider,
                                public std::enable_shared_from_this<WSAccessibleLinux>
{
  public:
    static std::shared_ptr<WSAccessibleLinux> Attach(NimDispatcher& loop);
    explicit WSAccessibleLinux(NimDispatcher& loop);
    ~WSAccessibleLinux() override;
    void Collect(NimScene& scene, NimRect pixels, const std::wstring& title);
    void Notify(uintptr_t window, WSAccessibleEvent event, const WSAccessibleNode& before,
                const WSAccessibleNode& after) override;
    void Remove(uintptr_t window) override;
    struct Target
    {
        std::shared_ptr<WSAccessibilityTree> tree;
        WSAccessibleNode node;
        bool application = false;
    };
    Target Resolve(const char* path);
    GVariant* Read(const Target& target, const char* iface, const char* key);
    GVariant* Call(const Target& target, const char* iface, const char* method, GVariant* args);
    bool Write(const Target& target, const char* iface, const char* key, GVariant* value);
    GDBusInterfaceInfo** Interfaces(const char* child);

  private:
    NimDispatcher& loop_;
    GMainContext* context_ = nullptr;
    GDBusConnection* bus_ = nullptr;
    GDBusNodeInfo* schema_ = nullptr;
    std::future<GDBusConnection*> connecting_;
    guint treeId_ = 0, cacheId_ = 0;
    int applicationId_ = 0;
    std::string busName_, desktopBus_, desktopPath_;
    static GDBusConnection* Connect();
    void Pump();
    void Register();
    void Visit(NimScene& scene, NimNode& node, uint64_t parent, bool enabled, NimRect origin);
    static std::string Schema();
    static std::string Path(uintptr_t window, uint64_t id);
    static std::vector<std::string> Names(const Target& target);
    static std::vector<std::pair<const char*, WSAccessibleAction>> Actions(const Target& target);
    static uint32_t Role(const Target& target);
    static GVariant* States(const Target& target);
    GVariant* Ref(uintptr_t window, uint64_t id) const;
    GVariant* Parent(const Target& target) const;
    GVariant* Children(const Target& target) const;
    GVariant* Cache();
    void Signal(const char* path, const char* signal, const char* detail, int first, int second,
                GVariant* value);
};
#endif
