# NIM SDK 接入与升级

## 开发时接入

使用 CMake 3.20 及以上版本和 C++17。先编译 NIM 动态库，再独立配置消费工程。可以只复制 `examples/SDK` 作为独立工程，不需要把 NIM 加入应用的源码树。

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

1. `WSMainWin32.cpp` 和 `WSMainLinux.cpp` 各自负责检查运行时版本、加载内嵌主题、创建窗口和启动消息循环。
2. `resources/themes/default/global.xml` 定义全局字体与颜色。`layout.xml` 用纵向布局容纳工具栏和图表，工具栏中的步进框采用右侧上下箭头。
3. `WSExample.h` 由两端共用。它读取图表属性说明中的默认线宽，在父容器上接收 `commit` 事件，调用 `WSProperty::Apply` 更新折线宽度。连接由窗口持有，关闭时自动解绑。

## 预编译依赖

Windows 和 Linux 均在编译所需配置后安装。每个操作系统、架构及编译配置使用各自的库目录。不同主版本放到不同安装前缀。同一架构的完整界面版和仅核心版也应分别安装，以免后一份导出覆盖前一份。

```sh
cmake --install build/linux --prefix /opt/deps/nim-2
cmake -S examples/SDK -B build/consumer -DCMAKE_PREFIX_PATH=/opt/deps/nim-2
cmake --build build/consumer
```

复制整个安装目录，再将 `CMAKE_PREFIX_PATH` 指向新位置。也可以将 `Nim_DIR` 指向 `lib/cmake/Nim`。使用 Windows 的单配置生成器时显式指定 `CMAKE_BUILD_TYPE`。多配置生成器需要安装对应配置。若只有 Release，请在消费工程配置时加 `-DCMAKE_CONFIGURATION_TYPES=Release`。不要将 Debug 与 Release 的 DLL 复制到同一个应用目录。

| 路径 | 用途 |
| --- | --- |
| `include/core/NimVersion.h` | 编译时版本、ABI 主版本、运行时查询接口 |
| `include/duilib/Widgets/WSControls.h` | 控件、属性描述、事件、布局的公共入口 |
| `include/notices/<平台>` | 当前平台的声明头文件，界面库目标自动加入搜索路径 |
| `lib/<系统>-<架构>/<配置>` | DLL、导入库或 SO 及所需的随库数据 |
| `lib/cmake/Nim` | 可移动的 CMake 配置、目标和资源函数 |
| `share/Nim` | 版本记录与接入说明 |

## 应用侧 CMake

```cmake
find_package(Nim 2 CONFIG REQUIRED COMPONENTS Core UI)
target_link_libraries(my_app PRIVATE Nim::UI)
nim_copy_runtime(my_app)
nim_embed_resources(my_app "ui")
```

`Nim::UI` 传递 `Nim::Base`、`Nim::Core`、公共包含目录、C++17 要求和平台宏。资源目录相对于当前 CMake 源目录，可按需省略。`nim_copy_runtime` 复制到目标程序所在目录，Linux 以 SONAME 命名，并设置 `$ORIGIN`。系统图形栈和可选的系统文件选择工具仍由目标操作系统提供。

只需要核心功能时以 `-DNIM_BUILD_UI=OFF` 配置 NIM，使用以下方式接入。

```cmake
find_package(Nim 2 CONFIG REQUIRED COMPONENTS Core)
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

- 当前版本为 2.0.0，ABI 主版本为 2。控件基类、虚函数表及委托布局已经变化。升级旧工程时同步更新头文件、导入库和运行库，重新编译应用及所有插件。原有 XML 标签、`changed`、`Subscribe`、`WSWidget::Create` 和 `Nim::UI` 保留。
- Linux 的共享库使用 `.so.2` 加载名。Windows 保留原 DLL 名，文件属性记录产品版本。安装同一套 SDK 的全部运行库，避免搜索路径里混入其他版本。
- `NimVersion::Runtime()` 返回已加载的核心库版本。`NimVersion::Compatible()` 检查核心库 ABI 主版本和最低次版本。它不能判断编译器、标准库、运行时或其他 DLL 是否兼容。
- Windows 消费端使用与库兼容的 MSVC 工具链、架构和动态 CRT。Debug 对应 `/MDd`，Release 对应 `/MD`。Linux 的编译器、libstdc++ ABI 和目标系统运行库需要匹配。跨模块传递标准库对象时尤需保持一致。
- 后续若改变已导出类的对象大小、虚表、导出签名或所有权约定，应更新 ABI 主版本。新增保持二进制兼容的接口可增加次版本。修订版本用于兼容性修复。
- 对外头文件在 `cmake/NimPublicHeaders.cmake` 维护。调整公共 API 时同时更新其编译依赖、独立示例和变更说明。
