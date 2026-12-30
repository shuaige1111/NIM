# NIM Desktop UI

[简体中文](README.md) · **English**

NIM is a C++17 desktop UI library for Windows and Linux. Define the layout in XML and handle events in C++. [WSGallery](examples/WSGallery) presents 95 cross-platform controls in an overview and 16 interactive demos. [WSDesigner](examples/WSDesigner) lets you place controls, edit properties and preview a layout.

[Run the demo](#run-wsgallery) · [Find a control](#find-an-example) · [Control headers](duilib/Widgets/WSControls.h) · [Integration guide in Chinese](docs/integration.md)

## WSGallery on Windows

![WSGallery on Windows showing the chart, range slider, color picker and progress ring](docs/images/wsgallery-windows.png)

## WSGallery on Linux

![WSGallery on Linux showing the chart, range slider and color picker](docs/images/wsgallery-linux.png)

## Run WSGallery

Use CMake 3.20 or later. Run the commands from the repository root. The executable and runtime files go into `bin`.

### Windows

Open an x64 MSVC developer shell with Ninja available. Replace `release` with `debug` in both commands for a debug build. Debug executables are in `bin\Debug`.

```bat
cmake --preset release
cmake --build --preset release --target WSGallery WSDesigner
bin\WSGallery.exe
```

### Linux

For optional multi-monitor detection on Ubuntu, install `libx11-dev` and `libxrandr-dev` before configuring the build.

Use an X11 or XWayland session. On Ubuntu, install the development packages you need. Zenity provides the file and folder dialogs.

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

## Edit a layout

Run `bin\WSDesigner.exe` or `./bin/WSDesigner`. Select **打开文件** (Open) to load the [resizable workspace](examples/WSDesigner/layouts/workspace.xml) or [the dashboard shown below](examples/WSDesigner/layouts/dashboard.xml), or drag a control from the palette onto the canvas.

![WSDesigner on Linux showing a selected task table, column tools and editable properties](docs/images/wsdesigner-linux.png)

- Select **整页** to configure the window and root layout. Drag a selection rectangle or Ctrl-click siblings, then group them in a row, column or grid. Nested layouts also support wrapping, forms, stacked pages and anchoring.
- Double-click a column title or cell to edit it. The table toolbar adds and removes rows and columns.
- Click a property value to type, a color swatch to choose a color, or the arrows on the right to adjust a number. Select a `WSSpinBox` and change **按钮布局** to switch its button placement.
- Select **预览** to try the controls. To paste a layout, select **导入 XML**, then **应用 XML**. Select **另存为** to save a file.

## Use NIM in an application

The [standalone example](examples/SDK) uses `find_package(Nim 3 CONFIG REQUIRED COMPONENTS Core UI)` and `nim_add_application`. Windows and Linux share [WSMain.cpp](examples/SDK/WSMain.cpp). `WSApplication` manages windows and the event loop. A spin box changes the line width in a chart through an event handler on the parent container. Point `Nim_DIR` to the `nim-config` directory of a completed build or use the installed SDK prefix. Version 3 changes the binary interface. Update headers and libraries together and rebuild applications and plugins. See the [SDK guide](docs/sdk.md) and [change log](CHANGELOG.md) in Chinese.

## Desktop components and browser

Build `WSDesktopExample` to explore [dialogs, menus and desktop notifications](examples/Components). The example covers modal windows, multiple file selection, queued toasts, notification history and the system tray.

The [browser example](examples/Browser) demonstrates two-way messaging between JavaScript and C++. Configure with `-DNIM_WITH_CEF=ON` and build `WSBrowserExample`. CMake downloads the matching official CEF distribution unless you set `NIM_CEF_ROOT` to an extracted SDK. Set `browsermode` to `offscreen` or `native` in the layout before opening the window. The [SDK guide](docs/sdk.md#cef-浏览器) contains setup details in Chinese.

## Plugins and accessibility

Register a control in the application or build the [independent plugin](examples/Plugin) and [host](examples/PluginHost) using the SDK. Native plugins require explicit trust. Windows uses UI Automation and Linux uses AT-SPI2 via GIO. In a build with the inspector enabled, press F12 and select the accessibility tree. The [SDK guide](docs/sdk.md#第三方控件接入) covers registration, plugin loading and accessibility settings in Chinese.

## Find an example

On the **数值与颜色** page, use the selector next to **曲线数量** to switch between buttons on both sides and stacked arrows on the right.

Open **查找控件** (Find controls) in the sidebar and type a class name such as `WSRangeSlider`. Choose a result and press Enter. The **交互示例** tab runs the demo. Switch to **XML 布局** or **C++ 事件** to copy the matching layout or event handler.

| Try this | Gallery page | Controls |
|---|---|---|
| Change the visible range and color of a chart | 控件总览 | `WSChart`, `WSRangeSlider`, `WSColorPicker` |
| Split a workspace and drag its dividers | 工作区布局 | `WSMdiArea`, `WSSplitter`, `WSLayerTree` |
| Filter rows and double-click a cell to edit it | 表格与列表 | `WSSearchBox`, `WSGridEx` |
| Choose a file or folder and copy its path | 文件与目录 | `WSFilePicker`, `WSDirectoryPicker` |
| Switch themes and invoke a shared command | 主题与按钮 | `WSButton`, `WSIconButton`, `WSMenuBar` |
| Edit records and preserve selection after sorting | 数据模型 | `WSGridEx`, `WSTreeGrid`, `WSPropertyGrid` |
| Edit text, compare changes and page through a report | 文档与文件 | `WSCodeEditor`, `WSDiffViewer`, `WSReportViewer` |
| Pan the timeline and adjust task durations | 计划与标尺 | `WSGanttChart`, `WSMinimap`, `WSRuler` |

The default gallery build includes the F12 inspector. Click a control to see its bounds and drawing time. Hold Ctrl to interact with the underlying controls, or press Esc to exit inspection mode.
