# 应用接入指南

[返回首页](../README.md) · [控件目录与事件](ws_widgets.md) · [SDK 与版本](sdk.md) · [示例工程](../examples/WSGallery)

NIM 采用 C++17 和 CMake。仓库内的示例链接 `Nim::UI`，独立应用可以使用安装后的公共头文件和预编译动态库。

| CMake 目标 | 主要功能 | 动态库 |
|---|---|---|
| `Nim::Core` | 日志、日期、表格数据、图表计算和二维码 | NimCore |
| `Nim::Base` | 消息循环、工作线程和底层工具 | NimBase |
| `Nim::UI` | 窗口、布局、输入和控件 | NimDui |

只需要数据和日志时，执行 `cmake -S . -B build/core -DNIM_BUILD_UI=OFF` 和 `cmake --build build/core --target NimCore`。只编译界面库时可以选择 `NimDui` 目标，或同时设置 `-DNIM_BUILD_GALLERY=OFF -DNIM_BUILD_DESIGNER=OFF`。应用不需要运行时检查器时可设置 `-DNIM_ENABLE_INSPECTOR=OFF`。

Linux 优先使用系统开发包。需要 XIM 输入法支持时，可安装 `libxcb-imdkit-dev` 并启动输入法服务。若已将开发包解压到本地，可用 `NIM_LINUX_DEPS` 指定包含 `include` 和 `lib` 的目录。

## 窗口入口

新应用可直接使用 [统一应用入口](sdk.md#统一应用入口)。`WSApplication` 启动系统消息循环，`WSWindow` 创建窗口并查找控件，`WSDispatcher` 将工作线程结果投递给界面。下文的原生接口供需要直接管理平台窗口的应用使用。

## 选择和切换渲染器

应用包含 [duilib/Portable/Renderer.h](../duilib/Portable/Renderer.h)，链接 `Nim::UI`。应用可以在初始化 UI 之前设置默认后端，也可以在控件事件中调用同一接口直接切换。窗口和控件实例继续使用，下一帧重新绘制。

```cpp
#include <duilib/Portable/Renderer.h>

using Backend = WSRenderer::Backend;

// 应用启动前或界面事件中均可调用。
const bool changed = WSRenderer::SetBackend(Backend::Native);
```

| 参数 | Linux | Windows |
|---|---|---|
| `Backend::Skia` | Skia | Skia |
| `Backend::Native` | Cairo | GDI+ |
| `Backend::Cairo` | Cairo | 不可用 |
| `Backend::GdiPlus` | 不可用 | GDI+ |

`Available` 查询当前平台和编译配置是否提供该后端。`Current()` 返回当前选定的实际后端，`Name()` 返回相应的小写名称。重复选择当前后端会返回 `true`。创建窗口后，应在这些窗口所属的同一 UI 线程调用。目标不可用、窗口分属不同线程或新画布分配失败时，`SetBackend` 返回 `false`，原有窗口继续使用之前的后端。切换时不要跨帧保存窗口的绘图上下文指针。

WSGallery 顶部的分段控件直接调用 `SetBackend`。可先在图表页改变显示范围，再切换顶部的渲染器，对比文字和线条。事件绑定见 [WSGalleryData.cpp](../examples/WSGallery/WSGalleryData.cpp) 的 `BindRenderer`。总览页的「C++ 事件」也提供可复制片段。

## 提供头文件和预编译库

在本仓库编译完成后使用 `cmake --install`，将 `--prefix` 指向接收方保存依赖的目录。安装目录含头文件、动态库、运行时依赖、CMake 配置及声明文件。示例程序和实现源码保留在原工程。

```bash
cmake --install build/linux --strip --prefix /path/to/dependencies/nim
```

Windows 在每个配置编译完成后分别安装，两个配置使用同一个目标目录。

```bat
cmake --preset debug
cmake --build --preset debug --target NimDui
cmake --install build/debug --prefix D:/dependencies/nim
cmake --preset release
cmake --build --preset release --target NimDui
cmake --install build/release --prefix D:/dependencies/nim
```

| 安装位置 | 内容 |
|---|---|
| `include` | `base`、`core`、`duilib`、`runtime` 的接口头文件 |
| `include/notices/<平台>` | 当前平台的 `NimNotices.h` |
| `lib/linux-<架构>/<配置>` | 当前架构的共享库及可选的输入法运行库 |
| `lib/windows-<架构>/Debug`、`lib/windows-<架构>/Release` | 当前配置的 DLL、导入库和运行时数据文件 |

架构目录使用 `x64` 或 `arm64`。部署时将对应配置下的全部运行时文件放在程序旁边，包括 Windows 目录中的 `icudtl.dat`。应用只需使用 NIM 的公共接口。

使用方将 `include` 和对应平台的声明目录加入头文件搜索路径，按系统与配置链接动态库。Windows 使用 `COMPONENT_BUILD`、`UILIB_DLL`、`UNICODE`、`_UNICODE` 和动态 CRT，Debug 对应 `/MDd`，Release 对应 `/MD`。运行时将需要的动态库放到程序旁边。Linux 应为程序与本地动态库设置 `$ORIGIN`。跨动态库传递的 C++ 类型要求匹配的编译器 ABI。

## 使用预编译 SDK

[独立示例](../examples/SDK) 可直接使用构建目录下的 `nim-config` 或安装后的包配置。3.x 的 ABI 和升级步骤见 [SDK 接入与升级](sdk.md)。

将 `CMAKE_PREFIX_PATH` 设为安装前缀，或将 `Nim_DIR` 指向其下的 `lib/cmake/Nim`。应用目标已经存在时，可直接使用以下配置。

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS UI)
target_link_libraries(my_app PRIVATE Nim::UI)
nim_copy_runtime(my_app)
nim_embed_resources(my_app "${CMAKE_CURRENT_SOURCE_DIR}/ui")
```

导出的 `Nim::UI` 传递公共头文件路径、相关编译定义以及 `Nim::Core` 和 `Nim::Base` 的链接要求。`nim_copy_runtime` 按目标配置复制动态库和所需数据文件，在 Linux 上追加 `$ORIGIN`。使用磁盘资源时可以省去最后一行。内嵌资源目录应包含 `themes` 下的布局文件。

## 控件结构

`duilib/Control` 保留基础控件，`duilib/Widgets` 提供跨平台扩展控件。基础表格 `WSGrid` 使用 `Present` 和记录标识。需要编辑、冻结列或虚拟行时使用 `WSGridEx` 的 `SetRows` 或 `VirtualRows`。WSGallery 展示 95 个扩展标签，支持按类名或中文名称检索控件，复制配套 XML 和 C++ 片段。Linux 通过 `NimDocument` 加载 XML，应用自绘标签可在载入前用 `RegisterCustomTag` 注册。

从仓库根目录执行 `cmake -P cmake/FormatWS.cmake` 整理 WS 文件。该命令读取本库的 `.clang-format`，统一 UTF-8 BOM 和 CRLF。

## 将资源编入程序

仓库内的示例通过 CMake 函数生成内嵌资源。使用预编译库时，`find_package` 同样提供资源编译函数，应用侧的声明文本来自已安装的头文件。

```cmake
nim_embed_resources(my_app "${CMAKE_CURRENT_SOURCE_DIR}/ui")
nim_embed_notices(my_app)
```

Windows 宿主在 `ui::GlobalManager::Startup` 之前打开嵌入的资源。校验失败时停止初始化，避免回退到工作目录中的文件。

```cpp
#include "NimEmbeddedResources.h"
#include "NimNotices.h"

// 放在宿主的初始化函数中。
if (!ui::GlobalManager::OpenEmbeddedResources(NimEmbeddedResources::bytes,
                                               sizeof(NimEmbeddedResources::bytes),
                                               NimEmbeddedResources::sha256))
{
    return false;
}
ui::GlobalManager::Startup(L"", {}, true);
```

默认将 `themes` 下的 XML、`lang` 下的 INI 和支持的图片、字体文件编入字节数组。CMake 在构建目录生成头文件。内嵌模式从内存读取 XML 和语言表，忽略磁盘上的同名文件。SHA-256 用于检查数据完整性，压缩后的内容仍可从程序中提取。宿主可在只读窗口中显示 `NimNotices::text`。使用普通文件模式的宿主仍可直接将资源根目录传给 `Startup`。

## Windows 基础控件

包含 `<duilib/UIlib.h>`。内置控件由 `duilib/Core/WindowBuilder.cpp` 注册，项目特有标签通过 `ui::GlobalManager::Startup` 的回调创建。宿主负责启动 DuiLib、提供自己的资源目录和主题。

```xml
<Window size="800,560">
  <VBox>
    <WSToolbar height="36" wrapat="2">
      <WSSelect name="range" width="140" choices="全部|最近一周" index="0" />
      <WSDate name="day" width="160" clock="0" />
      <WSEdit name="keyword" width="220" limit="64" />
    </WSToolbar>
    <WSGrid name="records" width="stretch" height="stretch" />
  </VBox>
</Window>
```

| 标签 | 用法 |
|---|---|
| `WSGrid` | 用 `Present` 提交表格和排序状态。设置行的 `identity` 可在刷新后保留选中项。通过 `sortBy`、`pick`、`context` 回调处理排序、选择和右键菜单 |
| `WSVisual` | `Chart` 接收 `ChartType::Bar`、`Pie` 或 `Line` 和数据序列。`QR` 生成本地二维码 |
| `WSSelect` | `choices` 使用竖线分隔选项，`index` 从 0 开始。可在 `choices` 前通过 `itemclass` 设置选项样式，或调用 `SetItems` |
| `WSDate` | `clock="0"` 显示日期，`clock="1"` 同时显示时间。`SetTime` 接收 `NimDateTime` |
| `WSEdit` | `limit` 控制输入长度 |
| `WSCheck`、`WSRadio` | 沿用 DuiLib 复选框和单选框的选中、分组与事件接口 |
| `WSToolbar` | `wrapat` 指定可用宽度不足时第一行保留的子控件数 |
| `WSViewport` | `Reset` 清除旧页面的查找项，等当前事件回调结束再销毁控件 |

扩展控件可使用 `body`、`small` 字体，缺少对应字体时使用主题默认字体。下拉框可使用 `bar`、`border` 颜色和 `pickitem` 样式。

## 模态窗口

用同一个所有者句柄调用 `Create` 和 `ShowModal(owner)`。窗口对象由调用者持有时，覆盖 `OnFinalMessage` 并调用 `ui::Window::OnFinalMessage`，避免基类 `WindowImplBase` 对栈对象执行自删除。需要异步返回时使用 `ShowModalFake(owner)`。

关闭时调用 `Close` 或投递 `WM_CLOSE`。由库统一恢复本次禁用的所有者和激活状态。新增的模态窗口、日期编辑、剪贴板及表格原生绘制代码集中在 `duilib/Platform/Win32`。上游窗口、消息循环和底层绘图仍使用 Windows API。

## 日志

宿主包含 `<core/NimLog.h>`，在初始化 UI 前传入日志绝对路径，释放 UI 和工作线程后再停止日志。

```cpp
NimLog::Start(logDirectory / "ui.log", NimLog::Level::Info);
NimLog::Info("app.start");
// 宿主在这里运行消息循环并清理窗口。
NimLog::Stop();
```

默认级别为 Info，支持 Debug、Info、Warning 和 Error。单文件上限为 5 MiB，保留 3 份轮转文件。路径不可写时 `Start` 返回 false 并尝试回退到标准错误流。日志实例独立于宿主的默认 spdlog 实例。调用方仅应传递可公开的 UTF-8 事件名和诊断信息。

## 上游来源与许可

- 网易云信 NIM Duilib Framework 基于 `f2e3dea9667bf0d7944886d1ea11897710c7cc32` 修改，保留 `LICENSE`、`duilib_license.txt` 和 `directui_license.txt`。DirectUI 对以营利为目的出售源文件有单独的书面同意条款。
- spdlog 1.15.3 使用随附头文件和内置 fmt 11.2.0。许可位于 `third_party/spdlog/LICENSE` 和 `third_party/spdlog/LICENSE-fmt`。
- Nayuki QR Code generator 使用随附的 C 源码，许可位于 `third_party/qrcodegen/LICENSE`。
- Feather 图标轮廓及许可位于 `third_party/feather`。
