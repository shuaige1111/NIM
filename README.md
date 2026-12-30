# NIM 桌面界面库

**简体中文** · [English](README.en.md)

NIM 是面向 Windows 和 Linux 的 C++17 桌面界面库。用 XML 排列控件，用 C++ 处理事件。[WSGallery](examples/WSGallery) 通过总览和 16 组交互示例展示 95 个跨平台控件。[WSDesigner](examples/WSDesigner) 可拖放控件、修改属性和预览布局。

[运行示例](#运行-wsgallery) · [查找控件](#查找示例) · [公共头文件](duilib/Widgets/WSControls.h) · [应用接入指南](docs/integration.md) · [SDK 与版本](docs/sdk.md) · [变更记录](CHANGELOG.md)

## Windows 运行效果

![Windows 版 WSGallery 控件总览，展示图表、范围滑块、取色器和进度环](docs/images/wsgallery-windows.png)

## Linux 运行效果

![Linux 版 WSGallery 控件总览，展示图表与颜色选择器](docs/images/wsgallery-linux.png)

## 运行 WSGallery

使用 CMake 3.20 或更高版本，在仓库根目录执行以下命令。程序和运行依赖输出到 `bin`。

### Windows

打开已配置 Ninja 的 MSVC x64 开发者命令行。需要调试时，在配置和编译命令中都使用 `debug` 预设，程序位于 `bin\Debug`。

```bat
cmake --preset release
cmake --build --preset release --target WSGallery WSDesigner
bin\WSGallery.exe
```

### Linux

运行示例需要 X11 或 XWayland 会话。多显示器检测可选安装 `libx11-dev` 和 `libxrandr-dev`。Ubuntu 用户可按需安装以下开发包。文件和文件夹对话框使用 Zenity。

```bash
sudo apt install build-essential pkg-config libxcb1-dev libcairo2-dev libpango1.0-dev \
    libxkbcommon-x11-dev libxcb-xkb-dev libarchive-dev libxml2-dev libssl-dev \
    libfontconfig1-dev libglib2.0-dev libxext-dev fonts-noto-cjk zenity
```

```bash
cmake --preset linux
cmake --build --preset linux --target WSGallery WSDesigner
./bin/WSGallery
```

## 使用布局设计器

运行 `bin\WSDesigner.exe` 或 `./bin/WSDesigner`。点击「打开文件」加载[自适应工作区](examples/WSDesigner/layouts/workspace.xml)或[截图中的任务面板](examples/WSDesigner/layouts/dashboard.xml)，也可以把控件从左侧拖到空白画布。

![Linux 版 WSDesigner，画布中的任务表格处于选中状态，右侧显示列名、列宽和表格属性](docs/images/wsdesigner-linux.png)

- 点「整页」设置窗口和根布局。框选或按 Ctrl 多选同级控件后，点「横向」「纵向」或「网格」组合。还可以拖入自动换行、表单、堆叠和锚点布局。
- 双击表头或单元格直接编辑。选中表格后，用画布上方的工具栏增删行列。
- 在右侧单击属性值输入内容。点色块选色，点数值框右侧的上下箭头微调。选中 `WSSpinBox` 后，可在「按钮布局」中切换左右按钮和右侧箭头。
- 「预览」用于操作当前布局。「导入 XML」可粘贴布局，确认后点「应用 XML」。用「另存为」保存文件。

更多操作和支持的 XML 范围见[设计器说明](docs/ws_widgets.md#布局设计器)。

## 在自己的应用中使用

[独立接入示例](examples/SDK) 使用 `find_package(Nim 3 CONFIG REQUIRED COMPONENTS Core UI)` 和 `nim_add_application`。Windows 与 Linux 共用 [WSMain.cpp](examples/SDK/WSMain.cpp)，由 `WSApplication` 管理窗口和消息循环。示例用步进框修改折线宽度，展示了属性读取、容器布局和事件绑定。从旧版升级需同步更新头文件与动态库并重编应用。控件的[属性、布局与事件接口](docs/ws_widgets.md#属性描述与事件路由)也可直接在 C++ 中使用。

## 桌面组件与浏览器

[桌面组件示例](examples/Components) 展示独立消息框、模态窗口、多级菜单、文件多选、浮动提示、通知中心和托盘。构建目标为 `WSDesktopExample`。使用方法见 [SDK 接入指南](docs/sdk.md#桌面组件)。

[浏览器示例](examples/Browser) 支持离屏绘制和原生子窗口，并演示网页与 C++ 双向通信。配置时加 `-DNIM_WITH_CEF=ON`，再编译 `WSBrowserExample`。首次配置可自动获取对应平台的 CEF 发行包，也可以指定 `NIM_CEF_ROOT`。详见 [浏览器使用说明](docs/sdk.md#cef-浏览器)。

## 控件扩展与无障碍

可在应用内注册控件，也可使用独立的 [插件 SDK 示例](examples/Plugin) 和 [插件宿主](examples/PluginHost)。插件按清单显式信任。Windows 使用 UI Automation，Linux 使用 AT-SPI2。启用检查器后按 F12 切换到无障碍树。[SDK 接入指南](docs/sdk.md#第三方控件接入)介绍了控件注册、插件加载和无障碍配置。

## 查找示例

在「数值与颜色」页，可在「曲线数量」旁切换左右按钮和右侧箭头。

在 WSGallery 侧栏打开「查找控件」，输入中文名或类名，例如「范围滑块」或 `WSRangeSlider`。选中结果后按回车进入「交互示例」。切换到「XML 布局」或「C++ 事件」即可复制对应代码。

| 想尝试的操作 | 示例页面 | 相关控件 |
|---|---|---|
| 调整图表的显示范围和颜色 | 控件总览 | `WSChart`、`WSRangeSlider`、`WSColorPicker` |
| 分屏显示文档，拖动分隔条 | 工作区布局 | `WSMdiArea`、`WSSplitter`、`WSLayerTree` |
| 筛选表格，双击编辑单元格 | 表格与列表 | `WSSearchBox`、`WSGridEx` |
| 选择文件或文件夹，复制完整路径 | 文件与目录 | `WSFilePicker`、`WSDirectoryPicker` |
| 切换主题，用快捷键执行同一条命令 | 主题与按钮 | `WSButton`、`WSIconButton`、`WSMenuBar` |
| 编辑记录，观察排序和选择联动 | 数据模型 | `WSGridEx`、`WSTreeGrid`、`WSPropertyGrid` |
| 对照原文、编辑文本，翻页查看报告 | 文档与文件 | `WSCodeEditor`、`WSDiffViewer`、`WSReportViewer` |
| 平移时间范围，调整任务工期 | 计划与标尺 | `WSGanttChart`、`WSMinimap`、`WSRuler` |

默认示例构建启用 F12 控件检查器。单击控件查看位置和绘制耗时，按住 Ctrl 可继续操作界面，按 Esc 退出检查。详细用法见[控件目录与事件](docs/ws_widgets.md)。
