# NIM 桌面界面库

**简体中文** · [English](README.en.md)

NIM 是面向 Windows 和 Linux 的 C++17 桌面界面库。用 XML 排列控件，用 C++ 处理事件。[WSGallery](examples/WSGallery) 通过总览和九组交互示例展示 50 个控件。

[运行示例](#运行-wsgallery) · [查找控件](#查找示例) · [公共头文件](duilib/Widgets/WSControls.h) · [应用接入指南](docs/integration.md)

## Windows 运行效果

![Windows 版 WSGallery 控件总览，展示图表、范围滑块、取色器和进度环](docs/images/wsgallery-windows.png)

## Linux 运行效果

![Linux 版 WSGallery 控件总览，展示宽窗口下的控件排列](docs/images/wsgallery-linux.png)

## 运行 WSGallery

使用 CMake 3.20 或更高版本，在仓库根目录执行以下命令。程序和运行依赖输出到 `bin`。

### Windows

打开已配置 Ninja 的 MSVC x64 开发者命令行。需要调试时，在配置和编译命令中都使用 `debug` 预设。

```bat
cmake --preset release
cmake --build --preset release --target WSGallery
bin\WSGallery.exe
```

### Linux

运行示例需要 X11 或 XWayland 会话。Ubuntu 用户可按需安装以下开发包。文件和文件夹对话框使用 Zenity。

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

## 查找示例

在 WSGallery 侧栏打开「查找控件」，输入中文名或类名，例如「范围滑块」或 `WSRangeSlider`。选中结果后按回车进入「交互示例」。切换到「XML 布局」或「C++ 事件」即可复制对应代码。

| 想尝试的操作 | 示例页面 | 相关控件 |
|---|---|---|
| 调整图表的显示范围和颜色 | 控件总览 | `WSChart`、`WSRangeSlider`、`WSColorPicker` |
| 分屏显示文档，拖动分隔条 | 工作区布局 | `WSMdiArea`、`WSSplitter`、`WSLayerTree` |
| 筛选表格，双击编辑单元格 | 表格与列表 | `WSSearchBox`、`WSGridEx` |
| 选择文件或文件夹，复制完整路径 | 文件与目录 | `WSFilePicker`、`WSDirectoryPicker` |
