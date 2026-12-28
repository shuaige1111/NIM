# NIM Desktop UI

[简体中文](README.md) · **English**

NIM is a C++17 desktop UI library for Windows and Linux. Define the layout in XML and handle events in C++. [WSGallery](examples/WSGallery) groups 50 controls into an overview and nine interactive demos.

[Run the demo](#run-wsgallery) · [Find a control](#find-an-example) · [Control headers](duilib/Widgets/WSControls.h) · [Integration guide in Chinese](docs/integration.md)

## WSGallery on Windows

![WSGallery on Windows showing the chart, range slider, color picker and progress ring](docs/images/wsgallery-windows.png)

## WSGallery on Linux

![WSGallery on Linux showing the same controls in a wider window](docs/images/wsgallery-linux.png)

## Run WSGallery

Use CMake 3.20 or later. Run the commands from the repository root. The executable and runtime files go into `bin`.

### Windows

Open an x64 MSVC developer shell with Ninja available. Replace `release` with `debug` in both commands for a debug build.

```bat
cmake --preset release
cmake --build --preset release --target WSGallery
bin\WSGallery.exe
```

### Linux

Use an X11 or XWayland session. On Ubuntu, install the development packages you need. Zenity provides the file and folder dialogs.

```bash
sudo apt install build-essential pkg-config libxcb1-dev libcairo2-dev libpango1.0-dev \
    libxkbcommon-x11-dev libxcb-xkb-dev libarchive-dev libxml2-dev libssl-dev \
    libfontconfig1-dev fonts-noto-cjk zenity
```

```bash
cmake --preset linux
cmake --build --preset linux --target WSGallery
./bin/WSGallery
```

## Find an example

Open **查找控件** (Find controls) in the sidebar and type a class name such as `WSRangeSlider`. Choose a result and press Enter. The **交互示例** tab runs the demo. Switch to **XML 布局** or **C++ 事件** to copy the matching layout or event handler.

| Try this | Gallery page | Controls |
|---|---|---|
| Change the visible range and color of a chart | 控件总览 | `WSChart`, `WSRangeSlider`, `WSColorPicker` |
| Split a workspace and drag its dividers | 工作区布局 | `WSMdiArea`, `WSSplitter`, `WSLayerTree` |
| Filter rows and double-click a cell to edit it | 表格与列表 | `WSSearchBox`, `WSGridEx` |
| Choose a file or folder and copy its path | 文件与目录 | `WSFilePicker`, `WSDirectoryPicker` |
