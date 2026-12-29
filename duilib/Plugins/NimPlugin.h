#pragma once
#include <stdint.h>

#define NIM_PLUGIN_API 1u
#ifdef _WIN32
#define WS_PLUGIN_EXPORT __declspec(dllexport)
#define NIM_CALL __cdecl
#else
#define WS_PLUGIN_EXPORT __attribute__((visibility("default")))
#define NIM_CALL
#endif
#ifdef __cplusplus
extern "C"
{
#endif

    // 所有字符串使用 UTF-8，指针只在当前调用期间借用。注册描述在初始化返回后保持有效。
    typedef struct WSStringV1
    {
        const char* data;
        uint32_t length;
    } WSStringV1;

    typedef struct WSRectV1
    {
        int32_t x, y, width, height;
    } WSRectV1;

    typedef struct WSCanvasV1
    {
        uint32_t size, version;
        void* context;
        void(NIM_CALL* fill)(void*, WSRectV1, uint32_t);
        void(NIM_CALL* line)(void*, int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t);
        void(NIM_CALL* text)(void*, WSRectV1, WSStringV1, uint32_t, int32_t, int32_t);
        void(NIM_CALL* arc)(void*, int32_t, int32_t, int32_t, double, double, uint32_t);
        void(NIM_CALL* pixels)(void*, WSRectV1, const uint32_t*, int32_t, int32_t);
        uint32_t surface, ink, accent, muted;
        int32_t font;
        double scale;
    } WSCanvasV1;

    enum WSInputTypeV1
    {
        WS_PRESS = 0,
        WS_DOUBLE,
        WS_CONTEXT,
        WS_MOVE,
        WS_RELEASE,
        WS_WHEEL,
        WS_KEY,
        WS_CANCEL,
        WS_BLUR,
        WS_LEAVE,
        WS_DROP,
        WS_MIDDLE,
        WS_RIGHT
    };
    enum WSKeyV1
    {
        WS_KEY_NONE = 0,
        WS_KEY_LEFT,
        WS_KEY_RIGHT,
        WS_KEY_UP,
        WS_KEY_DOWN,
        WS_KEY_HOME,
        WS_KEY_END,
        WS_KEY_ENTER,
        WS_KEY_ESCAPE,
        WS_KEY_BACK,
        WS_KEY_DELETE,
        WS_KEY_SPACE,
        WS_KEY_ALL,
        WS_KEY_COPY,
        WS_KEY_PASTE,
        WS_KEY_UNDO,
        WS_KEY_REDO,
        WS_KEY_CUT
    };
    typedef struct WSInputV1
    {
        uint32_t size, version, type, key;
        int32_t x, y, delta;
        uint32_t shift, ctrl;
        WSStringV1 text;
    } WSInputV1;

    typedef struct WSPluginHostV1
    {
        uint32_t size, version;
        void(NIM_CALL* log)(WSStringV1);
        void(NIM_CALL* refresh)(void*);
        void(NIM_CALL* emit)(void*, WSStringV1 action, WSStringV1 value, int32_t index);
        void(NIM_CALL* sync)(void*, WSStringV1 key, WSStringV1 value);
    } WSPluginHostV1;

    typedef struct WSAccessibleV1
    {
        uint32_t size, version;
        WSStringV1 role, name, description, value, unit;
        double current, minimum, maximum, step;
        uint32_t checked, readOnly;
    } WSAccessibleV1;

    typedef void(NIM_CALL* WSPropertyResultV1)(void* context, WSStringV1 result);
    typedef struct WSPropertyV1
    {
        uint32_t size;
        WSStringV1 key, label, initial, editor, choices, description;
        double minimum, maximum, step;
        uint32_t integral;
        int32_t(NIM_CALL* validate)(WSStringV1);
        // 可选的同步编辑器。接受修改时在返回前调用一次 result，取消则返回 0。
        int32_t(NIM_CALL* edit)(WSStringV1 current, void* context, WSPropertyResultV1 result);
    } WSPropertyV1;

    typedef struct WSControlV1
    {
        uint32_t size;
        WSStringV1 tag, label, category, keywords, events;
        int32_t width, height;
        uint32_t tabStop, propertyCount;
        const WSPropertyV1* properties;
        void*(NIM_CALL* create)(const WSPluginHostV1*, void*);
        void(NIM_CALL* destroy)(void*);
        void(NIM_CALL* set)(void*, WSStringV1, WSStringV1);
        void(NIM_CALL* draw)(void*, const WSCanvasV1*, WSRectV1, uint32_t flags);
        int32_t(NIM_CALL* input)(void*, const WSInputV1*);
        int32_t(NIM_CALL* accessible)(void*, WSAccessibleV1*);
        int32_t(NIM_CALL* perform)(void*, WSStringV1 action, WSStringV1 value);
    } WSControlV1;

    typedef struct WSPluginApiV1
    {
        uint32_t size, version;
        WSStringV1 id, release;
        uint32_t count;
        const WSControlV1* controls;
        int32_t(NIM_CALL* resource)(WSStringV1, const uint8_t**, uint32_t*);
    } WSPluginApiV1;

    typedef int32_t(NIM_CALL* NimPluginInitializeFn)(const WSPluginHostV1*, WSPluginApiV1*);
#ifdef __cplusplus
}

#endif
