# WS 桌面控件规范

本库同时服务 Windows 和 Linux。控件类、内部辅助类型和 XML 标签统一以 `WS` 开头，标签与类名大小写一致。原有基础控件也使用统一的 WS 名称。控件与应用业务和图形引擎解耦。

## 分层

- `duilib/Widgets` 存放公共状态、布局、绘制、交互和 XML 注册表。公开类型随 NimDui 动态库导出。
- 平台宿主只做输入转换、定时唤醒、绘图适配和窗口管理。控件内部使用逻辑坐标，平台在边界换算一次。鼠标捕获丢失或页面隐藏时结束拖动。
- 业务传入数据、图片、渲染回调与命令处理函数。窗口句柄、图形上下文及数据加载由宿主负责。界面事件在 UI 线程处理，耗时工作通过调度器回到界面线程。
- 源码采用 C++17、UTF-8 BOM、CRLF。新增控件需要同时注册两端，文档给出标签、属性和操作说明。

## 外观

`theme` 可选 `light`、`dark`、`business`、`office`、`ide`、`minimal`，未指定时跟随全局主题。密度 `density` 可选 `compact`、`normal`、`comfortable`。字号和行距独立于容器宽度。文本使用系统中文字体，数值编辑保留精度。可用状态同时用文字或图形区分。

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

「控件总览」的「C++ 事件」提供渲染器切换示例。左侧的「示例分类」展示总览和 16 组专题。「查找控件」支持输入中文名或 WS 类名，使用上下方向键选择结果，按回车或单击进入对应演示。右上角可在「交互示例」「XML 布局」「C++ 事件」之间切换。代码页的复制按钮只复制片段，代码区获得焦点后也可以按 Ctrl+C。回到交互页时保留原来的示例状态。

| 页面 | 可以试的操作 |
|---|---|
| 控件总览 | 调节数据区间和颜色，切换面积、折线和柱状，拖动进度滑块同步更新数值和进度环 |
| 图表与数据 | 切换 15 种图形，开关拖动，调整取样范围，点选数据和图例 |
| 工作区布局 | 在并排、页签、平铺、层叠之间切换，拖动分隔条，播放时间轴 |
| 表格与列表 | 搜索和编辑资源，点击表头排序，查看自绘进度、状态及操作记录 |
| 数值与颜色 | 控制图案范围、振幅、相位、线条数量及颜色，观察实时预览 |
| 输入与选择 | 选取日期区间、微调时分秒、编辑标签、筛选分类、执行命令 |
| 导航与命令 | 切换或重开页签，使用菜单和工具栏操作同一幅预览 |
| 状态与反馈 | 调整任务进度、取消与重试、发送示例消息、标记通知已读 |
| 图像与视口 | 缩放、平移、双击复位，比较多图联动和单独操作 |
| 文件与目录 | 打开系统选择窗口，粘贴或拖入本地路径，在本次选择记录中查看和复制路径 |
| 主题与按钮 | 选择五套主题，体验 Ctrl+J 与两个按钮共享命令，展开菜单、抽屉和提示 |
| 表单与校验 | 校验格式、IP 地址和单位，使用自动补全、级联选择与日历 |
| 数据模型 | 编辑单元格，反转数据顺序，按稳定标识保持选择 |
| 停靠与节点 | 拖动标题进行停靠，连接节点，切换到画布页 |
| 图标库 | 输入名称筛选图标，单击复制名称 |
| 文档与文件 | 比较两个文本版本、撤销与重做，翻页查看报告 |
| 计划与标尺 | 调整任务工期，在标尺或缩略图上移动视野 |

每个分类的 XML 和 C++ 片段共用一组控件名。代码中的 `Get<T>` 是 [WSGalleryData.h](../examples/WSGallery/WSGalleryData.h) 的查找辅助方法。[统一入口](../examples/WSGallery/WSMain.cpp) 将 `WSWindow::Find` 包装成查找函数交给 `Bind`。接入现有应用时也可按下文「数据和事件」直接获取控件。

完整演示的数据和回调位于 [WSGalleryDemos.cpp](../examples/WSGallery/WSGalleryDemos.cpp)，检索项目位于 [WSGalleryCatalog.cpp](../examples/WSGallery/WSGalleryCatalog.cpp)，可复制的短例位于 [WSGalleryCode.cpp](../examples/WSGallery/WSGalleryCode.cpp)。界面插图由 [WSGalleryArtwork.h](../examples/WSGallery/WSGalleryArtwork.h) 在内存中生成。文件与文件夹示例见 [WSGalleryFiles.cpp](../examples/WSGallery/WSGalleryFiles.cpp)，选择记录只保存在内存中。

## 控件目录

XML 标签区分大小写。单个节点上的 `name` 用于查找。列表用竖线分隔，分组或多行数据用英文分号分隔。属性名使用小写。控件会裁剪到自己的矩形，建议按示例给列表、弹出内容、日期和数值区留出空间。

| 控件 | 主要设置和交互 |
| --- | --- |
| WSSlider | `min max value step precision ticks unit showvalue`，支持拖动、滚轮、方向键和直接输入 |
| WSRangeSlider | `lower upper mingap`，端点不交叉，拖动选中区整体平移，Shift 配合方向键调上限 |
| WSAdjustSlider | 默认为 -1 到 1，拖动结束发送增量并回中 |
| WSSpinBox | `buttonlayout="sides"` 默认左右减加按钮，`buttonlayout="right"` 使用右侧上下箭头。支持直接输入、键盘和长按连续步进 |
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
| WSChart | 平滑曲线 curve、折线 line、面积 area、柱状 bar、散点 scatter、饼图 pie、热力 heatmap、环形 donut、雷达 radar、水平条形 horizontal、误差棒 error、堆叠 stacked、箱线 box、极坐标 polar。直方图数据由 `Histogram` 生成 |
| WSIcon | `icon` 指定名称，`size` 指定逻辑尺寸。用 `WSPainter::Icons()` 枚举内置图标 |
| WSButton、WSIconButton、WSToggleButton | `text icon appearance checked`，外观可设为 `primary` 或 `danger`，切换按钮发出 `change` |
| WSButtonGroup、WSSplitButton、WSMenuBar | `items` 指定选项，菜单的 `groups` 每组对应一个一级菜单。操作事件为 `command` |
| WSHyperlink、WSRating | 链接由应用处理 `command`。评分的 `max` 范围为 1 至 10 |
| WSPopup、WSPopover、WSTeachingTip | 用 `items title popupwidth` 设置窗口内的选项、标题和宽度 |
| WSMessageBox、WSDialog | 默认显示窗口内模态选项面板。调用 `WSDialogs::Install()` 后支持独立窗口，`presentation="inline"` 保留原有弹层 |
| WSBadge、WSAvatar、WSDivider | 徽标、文字头像、分隔线，`direction="vertical"` 使用竖线 |
| WSCard、WSExpander、WSDrawer | 子控件按垂直顺序分配空间。`expanded` 设置展开状态，抽屉支持 `side`、`panelwidth` |
| WSSkeleton、WSLoading、WSInfoBar、WSToolTip | 加载动画使用 `active`，信息条支持关闭，提示文字占据布局中的矩形 |
| WSForm、WSFormItem | `Field` 注册输入框及可选校验器，`Validate` 触发 `submit` 或 `invalid`，`Errors` 返回各字段错误。表单行支持 `labelwidth required error` |
| WSAutoComplete、WSTreeSelect、WSCascader | `items` 配置候选，层级用斜杠分隔，选中后从 `select` 事件获得完整值 |
| WSMaskedEdit、WSIPAddressEdit、WSHotkeyEdit、WSUnitEdit | 格式的 `#` 与 `A` 分别代表数字、字母。IP 输入支持 IPv4，数值输入可添加 `unit` |
| WSCalendar | 单日期选择，`text` 使用 YYYY-MM-DD。为完整月历保留九行高度 |
| WSTreeGrid | 用 `WSTreeModel` 或首列深度前缀显示层级，模型重排时按记录标识恢复折叠、锁定和显隐 |
| WSDockManager | `edges` 对应各子面板。拖动标题停靠，按 Shift 拖动可在容器中浮动。用 `SaveLayout` 和 `RestoreLayout` 保存及恢复布局 |
| WSNodeEditor | `Add`、`Connect`、`Remove` 编辑节点和连线，`Nodes`、`Links` 读取当前图 |
| WSCanvasEditor | 自由定位使用 `positions`，自动布局支持横向、纵向、网格、换行、表单、堆叠和锚点，规则见[测量与排列](#测量与排列) |
| WSCodeEditor | 多行输入、行号、基础 C++ 着色，双击选中整行。支持 `Find`、`Undo`、`Redo` 和 `readonly` |
| WSDiffViewer | `Compare` 对照两段文本，上下键切换差异。对齐矩阵超过 200 万格时按行号比较 |
| WSReportViewer | 用 `SetPages` 传入文本页，左右键翻页，滚轮浏览页内文字，Ctrl+C 复制当前页 |
| WSFileExplorer | 常驻文件列表，复用文件选择器的 `Open`、过滤器和目录导航。设置 `defer="true"` 可推迟目录读取 |
| WSGanttChart | `tasks` 每条记录依次为名称、起点、终点和 0 至 1 的进度。默认只读。启用 `editable` 后，拖动触发 `preview`，松开触发 `commit` |
| WSRuler、WSMinimap | 标尺通过 `SetRange`、`SetMarker` 设置区间和游标。缩略图的 `SetViewport` 和 `moved` 使用 0 至 1 的相对位置与尺寸 |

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
if (range)
{
    range->changed = [this](const WSChange& change)
    {
        if (change.action == L"preview")
        {
            PreviewRange(change.lower, change.upper);
        }
        else if (change.action == L"commit")
        {
            ApplyRange(change.lower, change.upper);
        }
    };
}
```

`PreviewRange` 与 `ApplyRange` 是示例里的应用成员函数。回调在界面线程执行，业务销毁时应解除自己持有的回调。单个控件的 `changed` 只保存最后一次赋值。多个观察者通过 `Subscribe` 分别订阅，接收者应持有返回的 `WSConnection`。连接析构或调用 `Disconnect` 时会解除订阅。一般属性变更以 `property:属性名` 发送给订阅者。

使用 `WSThemeManager::SetTheme`、`SetDensity` 和 `SetAccentColor` 更改当前界面线程的外观。控件上的局部主题或颜色优先。用 `WSProperty::Apply` 写入布尔、整数、浮点或宽字符串，`Read` 根据默认值类型读取。将同一个 `WSCommand` 交给按钮的 `BindCommand` 和 `WSShortcutManager::Bind`，可共享启用状态与执行函数。快捷键支持窗口范围，设置为 0 时供当前界面线程共享。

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

### 表格模型和批量编辑

`WSTableModel::Reset` 接收带唯一标识的 `WSRecord`。先把模型交给 `WSSortFilterModel::Source`，再调用 `SetModel(proxy, selection)`。多个视图可以共用 `WSSelectionModel`。树数据由 `WSTreeModel` 维护连续的父子顺序，`AddChild` 添加子节点，`RemoveBranch` 删除整支。

- `SetColumnDelegate` 配置整列，`SetRowDelegate` 覆盖属性表的值列。可选数字、复选、候选、颜色、日期、进度或只读类型。
- `headers` 中相邻同名分组共用上层表头。`frozenrows` 固定顶部数据行，`frozen` 固定左侧列。列宽及冻结列可由 `SaveColumns` 和 `RestoreColumns` 保存、恢复。
- `cellselection="true"` 开启拖动或按 Shift 选择矩形区域。Ctrl+C 复制制表符分隔的数据，Ctrl+V 需要允许编辑。粘贴先校验所有目标格。自定义模型要覆盖 `EditBatch` 才能整批写入多格。
- `SelectRange` 使用当前显示顺序，从 0 开始计数。`MergeCells` 使用数据源行号，只合并同一行内的连续列，不能跨过冻结边界。模型刷新后需要重新指定合并范围。`GroupTotals` 遍历当前筛选后的各行，按指定列分组求和。

### 图表数据与导出

`Append` 可限制单条序列的点数。`stacked` 按相同 X 值分别累计正负数。`box` 按 X 分组，显示四分位区间、中位数和极值。`polar` 用 X 表示角度、Y 表示半径，零度朝右。`error` 使用点的 `value` 作为上下误差。`Histogram` 接收样本和分箱数量，返回柱状序列。

`ExportSvg` 返回 UTF-8 字符串，`ExportPng` 和 `ExportPdf` 返回字节数组，保存位置由应用选择。两种二进制导出需要编入 Skia。导出失败时返回空结果。宽高范围为 80 至 32768，PNG 另有 33554432 像素的上限。

### 控件检查器

配置时设置 `NIM_ENABLE_INSPECTOR=ON`。F12 打开检查器，点击拾取控件，按住 Ctrl 可继续操作。面板展示当前绘制的 WS 控件、矩形、缩放、事件和绘制耗时，可临时更改密度与强调色。层级取自 WS 控件的事件父节点，未注册为 WS 控件的原生容器不会单独占用一层。Esc 退出。开发控件时，纯绘制更新可调用 `InvalidatePaint`，子控件位置变化使用 `InvalidateArrange`，需要重新测量时使用 `InvalidateMeasure`。

### 数值微调与颜色

`WSSpinBox` 未指定 `buttonlayout` 时，左边为减号，右边为加号。选择 `right` 后，输入框右侧显示上、下两个箭头。两种布局共享 `min`、`max`、`step`、`precision`、`unit` 和 `commit` 事件。在 WSGallery 的「数值与颜色」页可切换两种布局。

```xml
<WSSpinBox name="weight" min="1" max="64" step="1" value="2" buttonlayout="right" />
```

在 WSDesigner 中选中画布上的 `WSSpinBox`，在右侧「按钮布局」下拉框选择「左右减加按钮」或「右侧上下箭头」。这个属性只作用于选中的控件，保存的 XML 使用 `sides` 或 `right`。

切换布局会保留当前值及编辑中的文本。直接调用 `SetButtonLayout`，或通过 `Set(L"buttonlayout", L"right")` 设置。读取布局使用 `GetButtonLayout()`。

在步进框的 `commit` 回调中，`Value()`、`Get(L"value")` 和 `WSProperty::Read(*spin, L"value", 0.0)` 对应同一份已提交数值。输入中的临时文本在确认前不会覆盖它。使用 `SetValue` 时也会保存按范围和步长调整后的结果。读取小数时给 `Read` 传入浮点默认值。

```cpp
using Layout = WSSpinBox::ButtonLayout;
spin->SetButtonLayout(Layout::Right);
spin->SetButtonLayout(Layout::Sides);
```

`WSItemDelegate::Kind::Number` 默认是普通数值格。当 `step` 大于 0 时，表格允许在右侧用箭头增减。可分别设置 `minimum`、`maximum`、`initial` 和 `integral`。设计器为线宽和列宽配置了整数步长 1，视野比例等小数使用 0.01。图表线宽使用 `linewidth`，图标线宽使用 `weight`，图标的 0 表示自动选择线宽。

`Kind::Color` 用于单色，`Kind::ColorList` 用于以 `|` 分隔的颜色列表。单击色块或右侧箭头，可在弹层中选择预设颜色、调节色相、饱和度、明度和透明度，或输入 `#RRGGBB`、`#AARRGGBB`。点击确定或按 Enter 提交，按 Esc 或点击外部放弃修改。颜色列表可逐项添加、切换和移除。在设计器中单击色值文字也能直接输入。

### 属性描述与事件路由

`WSMetadata::Find(tag)` 返回控件注册信息，包含名称、首选尺寸、属性列表和事件名。`initial` 是新拖入控件时填充的示例数据，`defaultValue` 表示属性的默认值，空值可表示未指定或由上下文决定。`WSMetadata::Property(tag, key)` 返回属性的中文标签、说明、编辑方式和更新范围。两种查询在找不到记录时返回空指针。返回的描述由库持有。

```cpp
auto spin = WSWidget::Create(L"WSSpinBox");
spin->Configure({});
auto field = WSMetadata::Property(spin->tag, L"buttonlayout");
if (field && WSMetadata::Validate(spin->tag, field->name, L"right"))
{
    spin->Set(field->name, L"right");
}
```

`WSProperty::Apply` 在写入注册属性前执行校验，拒绝非法候选项、越界数值和错误颜色。直接 `Set` 保留旧接口的宽松行为。修改外观时只重绘，修改尺寸时重新测量，修改排列时重新布局。需要重新解析内容的属性仍通过 `Configure` 读取。修改表格列名、列宽或冻结行列时会保留已绑定的模型。替换行数据仍需通过控件的数据接口。

宿主通过 `BindHostProperties` 同步布局与命中检测使用的字段。内置 Windows 和 Linux 宿主已完成连接。应用调用 `Set` 即可调整可见性和参与布局的尺寸，避免覆盖宿主的连接。

控件事件从根节点向目标传递，再沿父链返回。两端宿主自动连接最近的 WS 父控件。自行组织非 XML 控件时使用 `SetEventParent` 建立弱引用。如下两个连接应由窗口或控制器持有。

```cpp
auto before = panel->OnEvent(L"pointer.press",
    [this](WSEvent& event)
    {
        if (IsLocked(event.source))
        {
            event.PreventDefault();
            event.StopPropagation();
        }
    }, true);

auto after = panel->OnEvent(L"commit",
    [this](WSEvent& event)
    {
        if (event.change)
        {
            SaveValue(event.source.Get(L"name"), event.change->value);
        }
    });
```

`IsLocked` 和 `SaveValue` 由应用提供。第三个参数为 `true` 时在捕获阶段调用。默认在目标或冒泡阶段调用。`StopPropagation` 停止向其他路由订阅者传播，`PreventDefault` 用于在捕获时阻止尚未执行的操作。已经发生的值变化不会自动回滚。事件中借用的输入、变化值和控件指针只在本次回调内有效。释放连接即退订。

输入事件包含 `pointer.press`、`pointer.double`、`pointer.move`、`pointer.release`、`pointer.wheel`、`pointer.context`、`key`、`drop`、`focus` 和 `blur`。可用 `*` 接收所有路由事件。属性变更为 `property:属性名`。保留的 `changed` 和 `Subscribe` 回调在目标上执行，父控件按需通过 `OnEvent` 监听。

`tabstop="false"` 使控件跳过 Tab 导航。`WSWidget::Focused(window)` 查询当前窗口的 WS 焦点。`WSShortcutManager::Occupied` 检查同一窗口中的快捷键占用，`Bind` 遇到重复项返回 false。窗口命令优先于界面线程的默认命令，编辑器保留常用的复制、粘贴和撤销组合键。

### 布局与窗口

打开 [workspace.xml](../examples/WSDesigner/layouts/workspace.xml) 可以看到一个有工具栏、侧边栏、指标网格、表格和底栏的完整窗口。改变窗口大小时，工具栏和侧边栏保留指定尺寸，内容区分配剩余空间。用「整页」修改根布局与导出窗口的逻辑宽高。设计画布的实际可用区域跟随设计器窗口。

- **排列整页**。点「整页」后选择「横向」「纵向」或「网格」。设计器为新整页布局生成 `Window` 和根 `WSCanvasEditor`。右侧可以修改间距、内边距和网格列数。
- **组合现有控件**。在画布空白处拖动框选，或按 Ctrl 逐个点选同一容器中的控件，再点排列方式。Ctrl+A 选中当前层全部对象。选中已有布局后可切换排列方向。
- **嵌套与排序**。从左侧拖入布局，再把新控件或已有控件拖入容器。「前移」「后移」调整同级顺序。选中对象树中的布局，点「解除布局」可保留子控件并移除分组。解除整页布局恢复自由定位。
- **固定尺寸与伸缩**。在横向或纵向容器中，选中子控件修改「布局尺寸」。填 `80` 表示固定 80 个逻辑像素，填 `*` 表示分配一份剩余空间，`2*` 表示两份。也可在父容器的「尺寸与权重」中批量填写 `48|*|2*`。空间不足时优先缩减弹性项。
- **自由定位**。没有设置 `layout` 或设置为 `free` 时，`positions` 按子控件顺序保存位置和尺寸。锚点布局会保存参考坐标。其他自动布局按容器实际尺寸计算位置。

| 属性 | 用法 |
| --- | --- |
| `layout` | `free`、`horizontal`、`vertical`、`grid`、`flow`、`form`、`stack`、`anchor` |
| `gap`、`inset` | 自动布局的相邻间距与四边内边距，单位为逻辑像素 |
| `tracks` | 横向布局分配宽度，纵向布局分配高度，缺省为等份 |
| `columns` | 网格列数，默认 2，按行从左向右排列 |

### 测量与排列

控件通过 `Measure(available)` 返回首选逻辑尺寸，再由父容器在 `Arrange` 时分配位置。设计器和应用中的 `WSCanvasEditor` 使用同一套计算规则。独立自绘宿主可以在排列前调用 `SetLayoutItems` 提供子项的测量数据。

| 位置 | 属性及行为 |
| --- | --- |
| 子项尺寸 | `layoutwidth`、`layoutheight` 指定首选值，`minwidth`、`minheight`、`maxwidth`、`maxheight` 限制尺寸。可用空间太小时以父容器边界为准 |
| 子项对齐 | `alignx`、`aligny` 使用 `start`、`center`、`end` 或 `stretch` |
| 横向与纵向 | `spacebefore` 和 `spaceafter` 在子项前后留出逻辑像素。弹性空间使用 `tracks` 中的权重和一个空容器 |
| 网格 | `colspan`、`rowspan` 控制每个子项占用的列数和行数，默认各 1 |
| 自动换行 | `layout="flow"` 按首选宽度装入当前行，剩余宽度不足时换行。最低行高由 `flowheight` 给出 |
| 表单 | `layout="form"` 按标签、输入项的顺序排列，`labelwidth` 控制左列宽度，`flowheight` 控制行高 |
| 堆叠 | `layout="stack"` 仅显示 `index` 指定的一页。C++ 调用 `SetPage` 切换，第一页序号为 0 |
| 锚点 | `layout="anchor"` 以扣除内边距后的 `basis="800,600"` 为参考尺寸，子项的 `anchors` 可组合 left、top、right、bottom。两边同时锚定时随容器拉伸 |

可以在设计器中打开 [工作区设置](../examples/WSDesigner/layouts/preferences.xml)。选中对象树里的 `pages`，把 `index` 从 0 改成 1 可在换行开关和跨行图表之间切换。调整窗口宽度时，表单标签列保留宽度，底部按钮分别贴近两端。示例只展示布局，按钮的保存及取消行为由应用绑定。

### 布局设计器

构建 `WSDesigner`，点击「打开文件」选择 UTF-8 XML，或把文件拖到设计画布。程序可接收一个 XML 文件路径作为启动参数。仓库提供[任务面板示例](../examples/WSDesigner/layouts/dashboard.xml)。

1. 搜索中文名或类名，按住左键从控件库拖到画布。单击只选中候选，拖出画布松开会取消。拖到容器内可添加子控件。
2. 选中控件后在右侧编辑属性，按回车确认。双击画布上的标题、表头或单元格可直接编辑。拖动右下角调整大小，移动及缩放时按 Shift 可临时取消 8 像素吸附。
3. 选中表格后可用上方工具栏增删行列。单击某列后，「当前列名」「当前列宽」只修改这列。「列名」「列宽」可用 `|` 批量设置。删除列会一起移除该列对应的数据，撤销可以恢复。
4. 「预览」将输入交给控件，返回设计模式后恢复设计值。「XML」可编辑当前布局。「导入 XML」提供空白编辑区，粘贴后点击「应用 XML」。错误会保留原有画布，可以修正后重试或放弃修改。
5. 「另存为」把布局写入 UTF-8 BOM 文件。「复制 XML」复制当前画布或 XML 编辑内容。

支持 `WSCanvasEditor`、单独的 WS 控件、带单个根布局的 `Window` 和嵌套控件。导入已有的 `HBox`、`VBox`、`Box`、`TabBox` 时使用简化预览，复杂样式请在宿主中核对。设计器新建布局通过 `WSCanvasEditor` 保存定位或排列规则，保留已有的窗口属性。外部样式、应用事件绑定和自定义标签需要在应用内处理。打开文件上限为 4 MiB，最多 2048 个对象。

### 当前范围

- 渲染视口的 `window` 是所在窗口的 HWND 或 XCB 窗口号。控件只接收通用画布和输入事件。
- 停靠、浮动和层叠位于父容器范围内。跨顶层窗口拖动、屏幕边缘自动停靠、独立系统弹出菜单尚未接入。
- 图表支持左右两套 Y 轴，分别自动计算量程，共享横向视野。使用 `axes="left|right"` 和 `types="line|curve"` 为两条序列分配坐标轴和线型。调用 `ExportSvg(1200, 720)` 可取得当前图表的 UTF-8 矢量图，文件路径由应用选择。全屏由所在窗口处理。日期和时间还没有日历、时钟弹层。
- Skia 文字排版使用 SkParagraph，字体来自 Windows DirectWrite 或 Linux Fontconfig。原生后端保留自己的字体测量和绘制方式。

## 编码与排版

从项目根目录执行 `cmake -P cmake/FormatWS.cmake`。需要能找到 clang-format 15 或更高版本，或通过 `-DWS_FORMATTER=...` 指定路径。脚本只整理 WS 控件、平台适配和示例，采用仓库的 `.clang-format`。所有项目新增和修改的 C++ 代码采用 Allman 风格，函数、类型、Lambda 和控制语句的左花括号单独占一行，与右花括号对齐。条件和循环体即使只有一行也要使用完整花括号。缩进 4 个空格，建议每行最多 112 列。一个函数只处理一个意图。输入回调按键盘、鼠标、提交与取消分别组织。对坐标换算、对象生命周期和非显然的规则写简短中文注释。


## 编辑与增量更新

- 输入框、表格单元格、步进框和代码编辑器共用 `WSTextDocument`。支持选区替换、剪切、复制、粘贴、撤销和重做。撤销历史记录发生变化的区间，最多保存 128 次操作。单行编辑将换行和制表符转为空格，多行编辑统一使用 LF。
- `WSTextCursor` 负责移动和删除，避免拆开 UTF-16 代理对，兼顾常用组合标记。代码编辑器按等宽列计算中文和制表符，单行输入按当前画布测量字形。`WSInputMethod::Caret` 提供输入法定位使用的逻辑矩形。Linux 的系统输入法需要可用的 XIM 后端和输入法服务。
- `WSChart::AppendBatch(series, points, maximum, follow)` 适合一批采样一次交给 UI 线程。普通序列按滑动窗口保留极值，只在批次结束时计算轴范围和申请重绘。堆叠图按横坐标重新求和。需要保留已有视野时将 `follow` 设为 false。
- `WSAbstractItemModel::ObserveChanges` 接收 `WSModelChange`，行列范围使用从 0 开始的闭区间。自定义模型的 `Changed()` 仍表示整体更新。只修改单元格时可传递 `Cells` 范围，表格保留编辑和选区。插入、删除、筛选或排序依据变化时仍可执行整体同步。
- `WSCanvasEditor` 复用尺寸和子项约束均未变的排列结果。在换行布局或非伸展对齐的子项上设置 `layoutwidth="auto"` 或 `layoutheight="auto"` 可按文字和主题计算首选尺寸。第一帧使用控件默认尺寸，画布测量完成后再排一次。
