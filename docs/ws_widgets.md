# WS 桌面控件规范

本库同时服务 Windows 和 Linux。控件类、内部辅助类型和 XML 标签统一以 `WS` 开头，标签与类名大小写一致。原有基础控件也使用统一的 WS 名称。控件与应用业务和图形引擎解耦。

## 分层

- `duilib/Widgets` 存放公共状态、布局、绘制、交互和 XML 注册表。公开类型随 NimDui 动态库导出。
- 平台宿主只做输入转换、定时唤醒、绘图适配和窗口管理。控件内部使用逻辑坐标，平台在边界换算一次。鼠标捕获丢失或页面隐藏时结束拖动。
- 业务传入数据、图片、渲染回调与命令处理函数。窗口句柄、图形上下文及数据加载由宿主负责。界面事件在 UI 线程处理，耗时工作通过调度器回到界面线程。
- 源码采用 C++17、UTF-8 BOM、CRLF。新增控件需要同时注册两端，文档给出标签、属性和操作说明。

## 外观

`theme` 可选 `light`、`dark`、`business`、`office`，默认 light。密度 `density` 可选 `compact`、`normal`、`comfortable`。字号和行距独立于容器宽度。文本使用系统中文字体，数值编辑保留精度。可用状态同时用文字或图形区分。

## 使用与编译

公共头文件是 `duilib/Widgets/WSControls.h`，链接 `Nim::UI`。在仓库根目录执行以下命令构建 WSGallery。环境准备见[首页](../README.md#运行-wsgallery)。

```sh
cmake --preset linux
cmake --build build/linux --target WSGallery --parallel 4
./bin/WSGallery
```

Windows 在 x64 开发者命令行里执行。

```bat
cmake --preset debug
cmake --build build/debug --target WSGallery --parallel 4
bin\WSGallery.exe
```

完整布局在 [gallery.xml](../examples/WSGallery/resources/themes/default/gallery.xml)，会随程序内嵌。默认使用 Skia。点击 WSGallery 顶部的「渲染器」可在 Skia 与当前平台的原生后端之间切换。Windows 提供 GDI+，Linux 提供 Cairo。应用侧通过 `WSRenderer::SetBackend` 设置，见 [选择和切换渲染器](integration.md#选择和切换渲染器)。窗口装饰和会话环境由应用选择。

```xml
<VBox childmargin="8">
  <WSMdiArea name="documents" items="主地图|评估" layout="split" ratios="0.65">
    <WSRenderView name="map" theme="dark" />
    <WSChart name="quality" type="scatter" names="轨迹" data="0:1,1:2,2:1.5" />
  </WSMdiArea>
  <WSRangeSlider name="intensity" height="42" min="0" max="255"
                 lower="30" upper="180" mingap="1" ticks="5" />
</VBox>
```

## WSGallery 导览

「控件总览」的「C++ 事件」提供渲染器切换示例。左侧的「示例分类」展示总览和九组专题。「查找控件」支持输入中文名或 WS 类名，使用上下方向键选择结果，按回车或单击进入对应演示。右上角可在「交互示例」「XML 布局」「C++ 事件」之间切换。代码页的复制按钮只复制片段，代码区获得焦点后也可以按 Ctrl+C。回到交互页时保留原来的示例状态。

| 页面 | 可以试的操作 |
|---|---|
| 控件总览 | 调节数据区间和颜色，切换面积、折线和柱状，拖动进度滑块同步更新数值和进度环 |
| 图表与数据 | 切换七种图形，开关拖动，调整取样范围，点选数据和图例 |
| 工作区布局 | 在并排、页签、平铺、层叠之间切换，拖动分隔条，播放时间轴 |
| 表格与列表 | 搜索和编辑资源，点击表头排序，查看自绘进度、状态及操作记录 |
| 数值与颜色 | 控制图案范围、振幅、相位、线条数量及颜色，观察实时预览 |
| 输入与选择 | 选取日期区间、微调时分秒、编辑标签、筛选分类、执行命令 |
| 导航与命令 | 切换或重开页签，使用菜单和工具栏操作同一幅预览 |
| 状态与反馈 | 调整任务进度、取消与重试、发送示例消息、标记通知已读 |
| 图像与视口 | 缩放、平移、双击复位，比较多图联动和单独操作 |
| 文件与目录 | 打开系统选择窗口，粘贴或拖入本地路径，在本次选择记录中查看和复制路径 |

每个分类的 XML 和 C++ 片段共用一组控件名。代码中的 `Get<T>` 是 [WSGalleryData.h](../examples/WSGallery/WSGalleryData.h) 的查找辅助方法。两个入口将 [Windows 宿主](../examples/WSGallery/WSMainWin32.cpp) 或 [Linux 场景](../examples/WSGallery/WSMainLinux.cpp) 的查找函数交给 `Bind`。接入现有应用时也可按下文「数据和事件」直接获取控件。

完整演示的数据和回调位于 [WSGalleryDemos.cpp](../examples/WSGallery/WSGalleryDemos.cpp)，检索项目位于 [WSGalleryCatalog.cpp](../examples/WSGallery/WSGalleryCatalog.cpp)，可复制的短例位于 [WSGalleryCode.cpp](../examples/WSGallery/WSGalleryCode.cpp)。界面插图由 [WSGalleryArtwork.h](../examples/WSGallery/WSGalleryArtwork.h) 在内存中生成。文件与文件夹示例见 [WSGalleryFiles.cpp](../examples/WSGallery/WSGalleryFiles.cpp)，选择记录只保存在内存中。

## 控件目录

XML 标签区分大小写。单个节点上的 `name` 用于查找。列表用竖线分隔，分组或多行数据用英文分号分隔。属性名使用小写。控件会裁剪到自己的矩形，建议按示例给列表、弹出内容、日期和数值区留出空间。

| 控件 | 主要设置和交互 |
| --- | --- |
| WSSlider | `min max value step precision ticks unit showvalue`，支持拖动、滚轮、方向键和直接输入 |
| WSRangeSlider | `lower upper mingap`，端点不交叉，拖动选中区整体平移，Shift 配合方向键调上限 |
| WSAdjustSlider | 默认为 -1 到 1，拖动结束发送增量并回中 |
| WSSpinBox | 两侧按钮按步进增减，中间输入数值 |
| WSTimeline | `interval` 毫秒，`items` 标记位置，播放、暂停、前后帧及数值跳转 |
| WSMdiArea | `layout` 支持 tabs、tile、cascade、split，双击标题切换单页，`closable` 开启关闭按钮 |
| WSTabBar | 共用文档的标签切换与关闭逻辑，子控件依次对应各标签 |
| WSSplitter | `direction="vertical"` 纵向分割，默认横向。三栏的 `ratios="0.2|0.75"` 表示两条分隔线的位置，双击可折叠 |
| WSDockWidget | 一个子面板，`text` 指定标题，支持折叠、容器内浮动和拖动定位 |
| WSToolBox | `items` 对应各个子页面，点击标题切换或收起 |
| WSRibbonBar | `categories` 指定页签，`groups` 按页分组，`icons` 配置命令图标字符 |
| WSStatusBar、WSSegmented、WSBreadcrumb | 状态项、分段选择、层级路径，按项发送命令 |
| WSSideNav、WSSteps | 支持当前项和键盘移动，`index` 从 0 开始 |
| WSFloatingToolbar、WSContextMenu | 工具条与菜单内容，可放入浮动面板或业务弹窗，显示位置由父容器决定 |
| WSSwitch、WSLegend | 开关用 `checked` 初始化。图例用 `colors` 和 `items` 一一对应 |
| WSGrid | 基础表格，使用 Present 提交整表，保留行标识、排序、选择和右键菜单回调 |
| WSGridEx | `items` 列名，`rows` 行数据，`widths` 列宽，`frozen` 冻结列数，`editable` 开启双击编辑 |
| WSPropertyGrid | 默认属性和值两列，仅值列可编辑 |
| WSLayerTree | 首列前缀 `&gt;` 的个数表示深度。支持折叠、显隐和锁定通知 |
| WSLogView | 默认级别与消息两列，区分 WARN 和 ERROR，位于末尾时追加自动跟随 |
| WSNotificationCenter | 点击通知标为已读，发出对应行的选择事件 |
| WSSearchBox、WSClearEdit | `placeholder maxlength required`，回车提交，支持清空、复制、粘贴 |
| WSMultiSelect、WSTagEdit | `checked` 指定初始选中项，标签支持回车添加和点击移除 |
| WSExpressionEdit | 候选字段插入、括号平衡提示，表达式求值由业务完成 |
| WSCommandPalette | 输入过滤，方向键和回车选择命令 |
| WSDateRangePicker、WSTimePicker | 日期使用 `YYYY-MM-DD~YYYY-MM-DD`，时间使用 `hh:mm` 或 `hh:mm:ss`。高度达到 9 行时显示月历，达到 3 行时显示时间微调。两次选日确定区间，滚轮切换月份或修改时间 |
| WSRenderView | 提供绘图、输入和叠加层回调，以及宿主窗口句柄与缩放值 |
| WSImageViewer、WSImageGallery | `Images()` 传入预乘透明度的 BGRA 像素。滚轮缩放、拖动平移、双击复位。相册支持 `columns` 和 `linked` |
| WSColorPicker、WSColorRamp | `colors` 指定色标，`position` 在 0 到 1 之间。选择器支持透明度和十六进制输入 |
| WSTaskProgress、WSToast | 任务支持进度、取消和失败重试通知。消息通过 `duration` 控制持续毫秒数 |
| WSSpinner、WSEmptyState | 动画等待和空状态，空状态可响应点击 |
| WSStatistic、WSGauge、WSProgressRing、WSSparkline | 数值、单位、量程、进度和逗号分隔的趋势数据 |
| WSFilePicker、WSDirectoryPicker | `path` 指定起始目录，`extensions="jpg;jpeg;png"` 筛选文件。点击选择栏或调用 `Browse()` 打开独立窗口，`embedded="true"` 保留内嵌列表 |
| WSFileDrop | 支持 Windows 文件拖放、X11 的本地 URI 列表和粘贴路径，控件不上传文件 |
| WSChart | 平滑曲线 curve、折线 line、面积 area、柱状 bar、散点 scatter、饼图 pie、热力 heatmap |

## 数据和事件

通过 `WSWidget::Tags()` 获取扩展控件注册列表，`WSWidget::Create()` 创建控件。通过 XML 创建时，两端自动调用 `Configure()`。在 C++ 里手动创建扩展控件后显式调用一次 `Configure()`。运行中使用控件专有方法更新数据。修改普通 XML 属性会重新读取配置，主题、密度和强调色可单独更新。

```cpp
// Linux 在加载布局之后取出共用控件。
auto* item = scene.Find(L"intensity");
auto range = item ? std::dynamic_pointer_cast<WSRangeSlider>(item->widget) : nullptr;
```

```cpp
// Windows 在 InitWindow 中取得宿主，需要引入 duilib/Platform/Win32/WSHost.h。
auto* host = dynamic_cast<WSHost*>(FindControl(L"intensity"));
auto range = host ? std::dynamic_pointer_cast<WSRangeSlider>(host->Widget()) : nullptr;
```

```cpp
if (range) {
    range->changed = [this](const WSChange& change) {
        if (change.action == L"preview")
            PreviewRange(change.lower, change.upper);
        else if (change.action == L"commit")
            ApplyRange(change.lower, change.upper);
    };
}
```

`PreviewRange` 与 `ApplyRange` 是示例里的应用成员函数。回调在界面线程执行，业务销毁时应解除自己持有的回调。单个控件的 `changed` 只保存最后一次赋值。

| 事件 | 载荷 |
| --- | --- |
| preview、commit、reset、cancel | 数值端点见 lower、upper，颜色结果见 value |
| play、pause、frame | 时间轴的当前帧见 index |
| select、close、layout | 文档序号或布局字符串。可调用 SaveLayout、RestoreLayout、Reopen |
| command、page、change | 按钮序号、页签、开关状态。Ribbon 的 column 表示命令分组 |
| sort、filter、edit、context | 表格 index 是源行号，column 是列号，value 为新值、排序方向或筛选词 |
| input、search、invalid、add、remove、check、uncheck | 输入值或目标条目 |
| point、legend | 图表 point 的 index 是原始点下标，column 是序列下标 |
| zoom、pan、pick | 图像缩放、偏移与本地路径 |
| retry、dismiss、action | 请求重试、消息消失、空状态点击 |

### 文件与文件夹

默认选择栏点击后打开独立的文件选择窗口。Windows 使用系统 `IFileOpenDialog`，文件夹模式使用 `FOS_PICKFOLDERS`。Linux 调用 Zenity，通过控件的定时回调接收结果。应用可调用 `Browse()` 打开窗口，并在 `changed` 回调中处理选择。两端都应从 `pick` 事件取结果，不依赖 `Browse()` 返回时已选定路径。

```xml
<VBox childmargin="12">
  <WSFilePicker name="image" height="42" title="打开图片"
                extensions="jpg;jpeg;png" placeholder="选择一幅图片" />
  <WSDirectoryPicker name="folder" height="42" title="选择文件夹" />
</VBox>
```

- `path` 是初始目录，`value` 是预先选中的有效路径，`button` 自定义按钮文字。使用 `mode="directory"` 也能把文件选择器设为文件夹模式。
- `Open(folder)` 设置下一次浏览的起始目录，`Directory()` 和 `Selection()` 读取当前位置和已选路径。确认后选择栏保留上次的目录。路径过长时省略左侧内容，回调和复制使用完整路径。
- 确认触发 `pick`，路径保存在 `value` 和控件的 `paths` 中。取消触发 `cancel` 并保留原选择。无效路径触发 `invalid`，点击清除按钮触发 `clear`。聚焦后可用回车或空格打开，Ctrl+C 复制，Ctrl+V 粘贴，Delete 清空。
- 若要在布局内显示目录列表，可设 `view="list"`。宿主自己提供地址栏和确认按钮时设 `embedded="true"`。这两种列表模式均保留单击选中、双击进入或确认、返回、上级目录和键盘导航。选中项触发 `select`，目录行的 `column` 为 1。切换目录触发 `navigate`。设置 `defer="true"` 可延迟到首次调用 `Open` 再加载目录。

### 图层树

`WSLayerTree` 的首列用 `&gt;` 数量表示深度。父节点有独立的展开箭头。勾选框控制显隐，文字区域选择行，最右侧的锁控制锁定状态。箭头、复选框和锁由画布绘制，颜色跟随主题和 `accent`。折叠、隐藏和锁定依次发送 `fold`、`hidden` 和 `lock` 事件，`index` 是源行号，`value` 为 `1` 表示已折叠、已隐藏或已锁定。

### 工作区、图表与大表

独立 `WSTabBar` 可用 `columns` 限定每行的页签数。`WSToolBox` 设置 `collapsible="false"` 后重复点击保持展开。`WSMdiArea` 设置 `doublelayout="false"` 后双击不切换布局。

`WSChart::Data` 接收多条 `WSSeries`。XML 的 `data` 用逗号分点，各点可写成 Y、X:Y 或 X:Y:强度，热力强度范围是 0 到 1。可配置 `threshold`、`bandstart`、`bandend`、`cell` 和 `legend`。默认禁止拖动。XML 中写 `draggable="true"` 或调用 `SetDragEnabled(true)` 才允许拖动平移和 Shift 拖动框选。用 `SetDragEnabled(false)` 关闭这两种操作，`DragEnabled()` 读取当前状态。切换开关不清空数据和视野。点选、图例与双击复位仍有效，滚轮缩放单独由 `zoom` 控制。用 `viewChanged` 调用另一幅图的 `SetView` 可同步视野，接收方不会回发同一事件。

`WSGrid` 使用 `WSTableData::Table` 和 `Present`。Windows 直接取得 `WSGrid`，Linux 通过节点的 `grid` 取得原表格状态。需要编辑、冻结列和虚拟数据源时使用 `WSGridEx`。两种表格的 XML 标签和数据接口分别保留。

`WSGridEx::SetRows` 提供本地数据。大表使用 `VirtualRows(count, reader)`，控件只请求当前视口所需的行，虚拟模式的排序、筛选和编辑持久化由数据源处理。右击表头筛选，拖动列边界调整宽度，Shift 加滚轮横向切换列，Ctrl+C 复制选中行。单元格输入完成后按回车提交，Esc 取消。

### 当前范围

- 渲染视口的 `window` 是所在窗口的 HWND 或 XCB 窗口号。控件只接收通用画布和输入事件。
- 停靠、浮动和层叠位于父容器范围内。跨顶层窗口拖动、屏幕边缘自动停靠、独立系统弹出菜单尚未接入。
- 图表支持左右两套 Y 轴，分别自动计算量程，共享横向视野。使用 `axes="left|right"` 和 `types="line|curve"` 为两条序列分配坐标轴和线型。调用 `ExportSvg(1200, 720)` 可取得当前图表的 UTF-8 矢量图，文件路径由应用选择。全屏由所在窗口处理。日期和时间还没有日历、时钟弹层。
- Skia 文字排版使用 SkParagraph，字体来自 Windows DirectWrite 或 Linux Fontconfig。原生后端保留自己的字体测量和绘制方式。

## 编码与排版

从项目根目录执行 `cmake -P cmake/FormatWS.cmake`。需要能找到 clang-format，或通过 `-DWS_FORMATTER=...` 指定路径。脚本只整理 WS 控件、平台适配和示例，采用仓库的 `.clang-format`。缩进 4 个空格，建议每行最多 112 列。一个函数只处理一个意图。输入回调按键盘、鼠标、提交与取消分别组织。对坐标换算、对象生命周期和非显然的规则写简短中文注释。
