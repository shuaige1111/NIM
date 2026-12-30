# NIM SDK 接入与升级

NIM 版本为 3.0.0。插件接口版本为 1，独立于 NIM 主版本。

## 开发时接入

使用 CMake 3.20 及以上版本和 C++17。先编译 NIM 动态库，再单独配置应用工程。可以只复制 `examples/SDK` 作为独立工程，不需要把 NIM 加入应用的源码树。

Windows 在 MSVC x64 开发者命令行执行。

```bat
cmake --preset release
cmake --build --preset release --target NimDui
cmake -G Ninja -S examples/SDK -B build/consumer-win -DCMAKE_BUILD_TYPE=Release -DNim_DIR="%CD%/build/release/nim-config"
cmake --build build/consumer-win --target NimConsumer
```

Linux 在库根目录执行。

```sh
cmake --preset linux
cmake --build --preset linux --target NimDui
cmake -S examples/SDK -B build/consumer-linux -DCMAKE_BUILD_TYPE=Debug -DNim_DIR="$PWD/build/linux/nim-config"
cmake --build build/consumer-linux --target NimConsumer
```

独立构建时，默认 Windows Release 和 Linux Debug 的程序与动态库保留在 `bin`。其他单配置构建和多配置生成器使用 `bin/<配置>`。仅核心库和原生绘制构建分别以 `bin/core`、`bin/native` 为输出根目录。每种配置使用独立构建目录，避免覆盖已导出的库。

构建目录下的 `nim-config` 供同一台开发机使用。它使用公共头文件清单生成的包含目录，库位置指向本机编译产物。应用可以在任意目录独立配置。需要迁移到其他机器时请使用安装前缀。

### 示例代码怎么读

1. `WSMain.cpp` 是两个平台共用的入口。窗口、资源和事件循环由 `WSApplication` 管理。
2. `resources/themes/default/global.xml` 定义全局字体与颜色。`layout.xml` 用纵向布局容纳工具栏和图表，工具栏中的步进框采用右侧上下箭头。
3. `WSExample.h` 由两端共用。它读取图表属性说明中的默认线宽，在父容器上接收 `commit` 事件，调用 `WSProperty::Apply` 更新折线宽度。连接由示例控制器持有，销毁时自动解绑。

## 桌面组件

在已有应用中使用 `find_package(Nim 3 CONFIG REQUIRED COMPONENTS Components)`，调用 `nim_add_application(MyDesktop COMPONENTS SOURCES main.cpp RESOURCES resources)`。已有目标可以链接 `Nim::Components` 并调用 `nim_copy_runtime(MyDesktop Components)`。公共入口为 `ui_components/WSDesktop.h`。完整示例在 `examples/Components`。

```cpp
WSDialogs::Install();
WSMessageOptions options;
options.title = L"关闭文档";
options.content = L"是否保存这次编辑？";
options.kind = WSMessageKind::Question;
options.buttons = {L"保存", L"不保存", L"取消"};
WSDialogs::Message(window, options, [](int result)
{
    if (result == 0)
    {
        // 在这里保存文档。
    }
});
```

在界面线程调用 `WSDialogs::Install()` 后，已有的消息框、对话框、菜单栏和弹出菜单可以打开独立窗口。需要窗口内弹层时设置 `presentation="inline"`。可向 `Install` 传入语言查询函数，标题、正文和按钮中以 `@` 开头的文字按资源 ID 查询。未安装时保留原有弹层行为。

| 需求 | 接口和行为 |
| --- | --- |
| 消息框 | `WSDialogs::Message` 接受信息、警告、错误或询问类型。按钮下标从 0 开始，关闭窗口返回 -1。最多 8 个按钮 |
| 自定义对话框 | `WSDialogs::Open` 读取布局文件，传入 `modal` 选择是否禁用父窗口。命名为 `accept` 和 `cancel` 的按钮分别返回 0 和 -1。其他按钮调用 `WSDialogs::Finish` 返回自定义结果 |
| 文件和文件夹 | `WSDialogs::Files` 在父窗口的消息循环里发起选择。结果为状态和路径列表。打开文件或文件夹时可启用 `multiple`。保存时设置 `save` 和 `fileName`。扩展名用 `.xml` 这样的后缀。Linux 需要 Zenity |
| 窗口管理 | `WSWindowManager::Register` 登记组与 ID。`ShowOnce` 可重新激活已打开的窗口。`Find` 和 `All` 返回借用指针，关闭后自动注销。`CloseAll` 可按组关闭 |
| 菜单 | `WSMenu::Show` 的锚点是父窗口客户区逻辑坐标。传入 `WSMenuItem` 树，支持图标、禁用、勾选、分隔、嵌套菜单和键盘选择。取消时 ID 为空。保存 `WSMenu::Bind` 返回的连接使快捷键持续生效 |
| 提示 | `WSNotification::Toast` 按父窗口排队显示，支持顶部、居中、底部、右下角。持续时间为毫秒，0 表示等候关闭。用 `Dismiss` 关闭当前提示 |
| 桌面通知 | `WSNotification::Send` 请求系统通知，服务不可用时回退到浮动提示。`ShowCenter` 显示进程内最近 100 条通知，`Clear` 清空历史 |
| 托盘 | 保持 `WSTrayIcon` 对象存活。Windows 使用系统托盘。Linux 优先使用 StatusNotifierItem，再尝试 XEmbed。确认 `Show` 返回 true 后再隐藏主窗口 |
| 阴影和圆角 | `WSShadow::Apply` 请求系统阴影。Windows 由 DWM 处理，Linux 由桌面合成器决定阴影效果。安装 X11、Xext 开发包后可使用 X Shape 圆角裁剪 |

`WSMenu::Load` 可以从内存中的 XML 创建菜单，读取成功后将结果交给 `Show`。传入布局资源中的菜单内容时先将其解码为宽字符串。每次显示时都可以调整菜单项状态。

```xml
<Menu>
  <Item text="文档" icon="file">
    <Item id="new" text="新建" shortcut="Ctrl+N" />
    <Item id="save" text="保存" enabled="false" />
  </Item>
  <Separator />
  <Item id="status" text="显示状态栏" checked="true" />
</Menu>
```

## CEF 浏览器

`NIM_WITH_CEF` 默认关闭。打开后会构建 `Nim::CEF` 动态库。配置时可通过 `NIM_CEF_ROOT` 指定官方二进制发行包的解压目录，其中应包含 `include`、`Release` 和 `Resources`。未指定时会从官方发行站下载当前平台对应的最小包并校验 SHA-256。下载与解压仅发生在构建目录内。

| 平台 | 编译浏览器示例 |
| --- | --- |
| Windows，MSVC 开发者终端 | `cmake --preset release -DNIM_WITH_CEF=ON`，然后执行 `cmake --build --preset release --target WSBrowserExample` |
| Linux，X11 或 XWayland | `cmake --preset linux -DNIM_WITH_CEF=ON`，然后执行 `cmake --build --preset linux --target WSBrowserExample` |

使用独立 SDK 时可以复制 `examples/Browser`。通过以下方式配置 CMake，消费工程无需包含 CEF 头文件。

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS CEF)
nim_add_browser_application(MyBrowser SOURCES WSMain.cpp RESOURCES resources)
```

应用实现 `int WSBrowserApplication::Run()`，在其中初始化 `WSApplication` 并打开主窗口。入口会先分派子进程，在 UI 线程调度 CEF 消息。退出时关闭浏览器并等待关闭回调。Windows 运行与应用 DLL 同名的 EXE，由官方启动器传递沙箱信息。构建时自动将 `chrome_elf.dll` 放在 EXE 同级，启动器在进入应用代码前就需要它。`libcef.dll` 和浏览器资源保留在 `cef` 子目录。Linux 保留 Chromium 的系统沙箱，运行环境需要允许相应的用户命名空间或提供管理员配置的沙箱。保留程序旁边完整的 `cef` 子目录、许可文件和语言资源。CEF 的进程锁按应用名隔离，Windows 使用 `%LOCALAPPDATA%/NIM/<应用名>/CEF`，Linux 使用 `$XDG_CACHE_HOME/NIM/<应用名>/CEF` 或用户目录下的 `.cache/NIM/<应用名>/CEF`。

```xml
<WSBrowser name="web" browsermode="offscreen" url="about:blank" zoomfactor="1" framerate="30" />
```

- `offscreen` 通过控件画布绘制网页和网页下拉弹层，支持宿主布局、缩放、鼠标、键盘和输入法提交。帧率范围为 1 到 60。需要浏览器原生子窗口时，在创建前指定 `browsermode="native"`。原生子窗口会遮挡同一区域的父窗口绘制内容。
- `LoadURL` 加载地址，`LoadHTML` 加载内存 HTML。`GoBack`、`GoForward`、`Reload`、`Stop` 用于导航。`SetZoom` 接受 0.25 到 5 倍。`Download` 请求保存文件。`DevTools` 控制开发者工具。
- `address`、`title`、`loading`、`loaded`、`popup`、`download` 和 `error` 通过控件事件交付。页面申请新窗口时，宿主收到 `popup` 事件，自行决定是否导航。
- 页面调用 `window.nimPostMessage(text)` 向宿主发送字符串。先用 `OnMessage` 指定允许的来源和处理函数。空来源仅允许该控件通过 `LoadHTML` 装入的页面。远程页面指定完整的 HTTP 或 HTTPS 来源，包括非默认端口。只接受主框架的消息。`PostToPage` 将回复放在页面 `nimmessage` 事件的 `detail` 字段中。`ExecuteJavaScript` 只用于应用自己提供的脚本。
- 设计器共用浏览器属性定义，显示静态预览。编辑布局不会启动浏览器或访问页面。

## 第三方控件接入

应用内控件可在创建窗口前调用 `WSRegistry::Register<T>` 注册类型和属性。注册成功后，布局 XML 就能使用对应的控件标签。示例见 `examples/PluginHost/WSMain.cpp` 中的 `WSExampleReading`。

独立插件可参考 `examples/Plugin`。在 CMake 中引入 `Plugin` 组件，声明源码、清单和资源目录。

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS Plugin)
nim_add_plugin(NimInstruments SOURCES Plugin.cpp MANIFEST plugin.json RESOURCES resources)
```

编译后将 `plugin.json` 与插件动态库放在同一目录。运行 `NimPluginHost` 示例时，把这个目录中 `plugin.json` 的绝对路径作为唯一参数传入。请使用编译输出目录里的清单。

宿主通过 `WSPluginManager::Inspect` 读取清单。确认来源可信后，依次调用 `Trust` 和 `Load`，再加载窗口布局。加载失败时，可从返回值的 `diagnostic` 字段读取原因。原生插件在宿主进程内执行，只加载来源可信的动态库。

### 无障碍配置

`NIM_ENABLE_ACCESSIBILITY` 默认开启。Windows 使用 UI Automation，Linux 通过 GIO 接入 AT-SPI2。若编译时开启了 `NIM_ENABLE_INSPECTOR`，可按 F12 打开检查器，切换到无障碍树查看控件信息。

## 预编译依赖

Windows 和 Linux 均在编译所需配置后安装。每个操作系统、架构及编译配置使用各自的库目录。不同主版本放到不同安装前缀。同一架构的完整界面版和仅核心版也应分别安装，以免后一份导出覆盖前一份。

```sh
cmake --install build/linux --prefix /opt/deps/nim-3
cmake -S examples/SDK -B build/consumer -DCMAKE_PREFIX_PATH=/opt/deps/nim-3
cmake --build build/consumer
```

复制整个安装目录，再将 `CMAKE_PREFIX_PATH` 指向新位置。也可以将 `Nim_DIR` 指向 `lib/cmake/Nim`。使用 Windows 的单配置生成器时显式指定 `CMAKE_BUILD_TYPE`。多配置生成器需要安装对应配置。若只有 Release，请在消费工程配置时加 `-DCMAKE_CONFIGURATION_TYPES=Release`。不要将 Debug 与 Release 的 DLL 复制到同一个应用目录。

| 路径 | 用途 |
| --- | --- |
| `include/core/NimVersion.h` | 编译时版本、ABI 主版本、运行时查询接口 |
| `include/duilib/Widgets/WSControls.h` | 控件、属性描述、事件、布局的公共入口 |
| `include/ui_components/WSDesktop.h` | 桌面窗口、通知、菜单和文件对话框 |
| `include/ui_components/Browser/WSBrowser.h` | 启用浏览器时提供的控件和应用入口 |
| `include/notices/<平台>` | 当前平台的声明头文件，界面库目标自动加入搜索路径 |
| `lib/<系统>-<架构>/<配置>` | DLL、导入库或 SO 及所需的随库数据 |
| `lib/cmake/Nim` | 可移动的 CMake 配置、目标和资源函数 |
| `share/Nim` | 版本记录与接入说明 |

## 统一应用入口

独立接入时在 CMake 中声明源码与资源目录。该函数在 Windows 使用 GUI 子系统，链接器从标准 `main` 进入。Linux 使用相同的入口和源文件。函数自动链接 `Nim::UI` 并为预编译 SDK 复制运行依赖。

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS Core UI)
nim_add_application(my_app SOURCES main.cpp RESOURCES resources)
```

以下示例使用 `examples/SDK/resources` 中的主题和布局。应用的控制器、连接和定时器要存活到消息循环退出。

```cpp
#include <duilib/Widgets/WSControls.h>
#include "NimEmbeddedResources.h"

int main()
{
    WSApplication app;
    WSWindow window(L"NIM SDK");
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) || !window.Load(L"layout.xml"))
    {
        return 1;
    }

    WSConnection committed;
    return app.Run(window, [&](WSWindow& ui)
    {
        auto chart = ui.Find<WSChart>(L"chart");
        auto width = ui.Find<WSSpinBox>(L"lineWidth");
        if (!chart || !width)
        {
            app.Quit(1);
            return;
        }
        committed = width->OnEvent(L"commit", [chart](WSEvent& event)
        {
            if (event.change)
            {
                WSProperty::Apply(*chart, L"linewidth", event.change->value);
            }
        });
    });
}
```

### 生命周期与线程

- 在 UI 线程创建应用和主窗口。`Initialize` 保存内嵌资源，`Load` 记录布局名，`Run` 打开资源并创建窗口。XML 解析和控件绑定发生在此阶段。初始化失败时可读 `LastError()`。
- 窗口的就绪回调内可通过 `Find<T>` 获取控件，`Focus` 请求焦点，`Screen()` 查询当前屏幕和缩放，`Handle()` 获取原生标识。`Open(layout, title, ready, modal)` 创建非阻塞子窗口，最后一个参数为 true 时禁用父窗口输入，子窗口关闭后恢复。主窗口关闭会终止循环并清理子窗口。
- 回调内先取得 `auto queue = ui.Dispatcher();`，再按值交给工作线程。工作线程使用 `queue.Post(task)` 或 `queue.After(delay, task)` 回到 UI 线程，投递失败返回 false。操作窗口和控件都在 UI 线程进行。界面对象可能提前销毁，异步任务优先捕获弱引用。
- `ui.Post(callback)` 在调用前重新检查窗口存活状态。`WSTimer::Start(queue, interval, task)` 使用毫秒间隔。调用 `Stop()` 或销毁定时器可取消后续触发。也可直接保存 `queue.Repeat` 返回的连接。已经执行中的回调会正常返回。
- `app.ReadResource(L"themes/default/layout.xml")` 在运行期读取资源原始字节。语言文件、图片和字体同样使用相对于资源根目录的路径，建议使用完全一致的大小写。读取失败返回空数组。单文件上限为 64 MiB，Linux 布局 XML 上限为 4 MiB。

### 屏幕与坐标

`WSScreen::pixels` 使用桌面物理像素，`scale` 表示每个界面逻辑像素对应的设备像素数。鼠标坐标使用 `Logical`，绘制矩形使用 `ToPixels`，相邻矩形共享转换后的边界。屏幕和窗口客户区使用不同原点，手动换算前需先转换到客户区。

Windows 接收窗口级 DPI 消息，调整窗口、布局、字形和命中范围。Linux 编译时检测 X11 与 XRandR 1.5 开发包。可选安装 `libx11-dev` 和 `libxrandr-dev` 后重新配置。按窗口与显示器的重叠面积选择显示器，优先采用显式 `NIM_UI_SCALE`，其次读取可用的 Xft DPI，然后使用显示器尺寸估算。缺少扩展或有效数据时回退到默认比例。XWayland 和虚拟屏幕可能只提供统一的桌面比例。

## 已有应用目标的接入方法

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS Core UI)
target_link_libraries(my_app PRIVATE Nim::UI)
nim_copy_runtime(my_app)
nim_embed_resources(my_app "ui")
```

`Nim::UI` 传递 `Nim::Base`、`Nim::Core`、公共包含目录、C++17 要求和平台宏。资源目录相对于当前 CMake 源目录，可按需省略。`nim_copy_runtime` 复制到目标程序所在目录，Linux 以 SONAME 命名，并设置 `$ORIGIN`。系统图形栈和可选的系统文件选择工具仍由目标操作系统提供。

只需要核心功能时以 `-DNIM_BUILD_UI=OFF` 配置 NIM，使用以下方式接入。

```cmake
find_package(Nim 3 CONFIG REQUIRED COMPONENTS Core)
target_link_libraries(my_tool PRIVATE Nim::Core)
nim_copy_runtime(my_tool Core)
```

使用同一份源目录独立编译仅依赖核心库的控制台示例，可按以下命令配置。该示例使用 `main.cpp` 查询版本，无需图形环境。

```sh
cmake -S . -B build/core-sdk -DNIM_BUILD_UI=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/core-sdk --target NimCore
cmake -S examples/SDK -B build/consumer-core -DNIM_EXAMPLE_CORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DNim_DIR="$PWD/build/core-sdk/nim-config"
cmake --build build/consumer-core --target NimConsumer
```

## 兼容约定

- 当前版本为 3.0.0，ABI 主版本为 3。本版调整了控件基类、文本编辑、图表和数据模型的对象布局。升级旧工程时同步更新头文件、导入库和运行库，重新编译应用及所有插件。原有 XML 标签、`changed`、`Subscribe`、`WSWidget::Create` 和 `Nim::UI` 保留。
- Linux 的共享库使用 `.so.3` 加载名。Windows 保留原 DLL 名，文件属性记录产品版本。安装同一套 SDK 的全部运行库，避免搜索路径里混入其他版本。
- `NimVersion::Runtime()` 返回已加载的核心库版本。`NimVersion::Compatible()` 检查核心库 ABI 主版本和最低次版本。它不能判断编译器、标准库、运行时或其他 DLL 是否兼容。
- Windows 消费端使用与库兼容的 MSVC 工具链、架构和动态 CRT。Debug 对应 `/MDd`，Release 对应 `/MD`。Linux 的编译器、libstdc++ ABI 和目标系统运行库需要匹配。跨模块传递标准库对象时尤需保持一致。
- 后续若改变已导出类的对象大小、虚表、导出签名或所有权约定，应先记录 ABI 影响，版本由项目维护者决定。新增保持二进制兼容的接口可增加次版本。修订版本用于兼容性修复。
- 对外头文件在 `cmake/NimPublicHeaders.cmake` 维护。调整公共 API 时同时更新其编译依赖、独立示例和变更说明。


### 从 2.x 升级

1. 让构建目录和安装前缀与 2.x 分开。升级 `find_package` 的主版本，更新应用、插件使用的全套头文件与动态库，删除应用部署目录中混入的旧副本并重新编译。
2. 保留现有平台宿主，或参考 `examples/SDK/WSMain.cpp` 切到统一入口。使用 `nim_add_application` 时不要重复添加 `wWinMain`、编译同一目录的资源或重复启动原生消息循环。
3. `NimVersion::Build()` 返回核心库的操作系统、架构、编译配置、编译器和功能位。应用启动时 `WSApplication::IncompatibleModule()` 返回第一个不匹配的模块名称，成功返回空指针。它校验已加载模块的完整版本、构建配置与功能组合。只使用旧宿主时也可主动调用该接口。若操作系统加载动态库时即缺少必要的符号，应用代码还没有机会报告错误。
4. 新增的应用、窗口、文本历史和图表数据使用独立实现对象。新增公共接口以向后兼容为优先，弃用入口使用 `NIM_DEPRECATED("替代方法")` 标注，并在变更记录中列出迁移方法。如需移除旧入口、调整已导出对象布局或虚函数签名，应先评估 ABI 影响并由项目维护者决定版本号。
