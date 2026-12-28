#include "WSControls.h"

class WSRegistry final
{
  public:
    struct WSEntry
    {
        const wchar_t* name;
        std::shared_ptr<WSWidget> (*create)();
    };

    template <class Widget> static std::shared_ptr<WSWidget> Make()
    {
        return std::make_shared<Widget>();
    }

    // XML 加载和控件目录共用此表，新增控件只登记一次。
    static const std::vector<WSEntry>& Entries()
    {
        static const std::vector<WSEntry> entries{
            {L"WSIcon", &Make<WSIcon>},
            // 数值与播放
            {L"WSSlider", &Make<WSSlider>},
            {L"WSRangeSlider", &Make<WSRangeSlider>},
            {L"WSAdjustSlider", &Make<WSAdjustSlider>},
            {L"WSSpinBox", &Make<WSSpinBox>},
            {L"WSTimeline", &Make<WSTimeline>},

            // 工作区
            {L"WSMdiArea", &Make<WSMdiArea>},
            {L"WSDockWidget", &Make<WSDockWidget>},
            {L"WSSplitter", &Make<WSSplitter>},
            {L"WSToolBox", &Make<WSToolBox>},
            {L"WSTabBar", &Make<WSTabBar>},

            // 导航与命令
            {L"WSRibbonBar", &Make<WSRibbonBar>},
            {L"WSStatusBar", &Make<WSStatusBar>},
            {L"WSSegmented", &Make<WSSegmented>},
            {L"WSBreadcrumb", &Make<WSBreadcrumb>},
            {L"WSSideNav", &Make<WSSideNav>},
            {L"WSSteps", &Make<WSSteps>},
            {L"WSFloatingToolbar", &Make<WSFloatingToolbar>},
            {L"WSContextMenu", &Make<WSContextMenu>},
            {L"WSSwitch", &Make<WSSwitch>},
            {L"WSLegend", &Make<WSLegend>},

            // 表格和树
            {L"WSGridEx", &Make<WSGridEx>},
            {L"WSPropertyGrid", &Make<WSPropertyGrid>},
            {L"WSLayerTree", &Make<WSLayerTree>},
            {L"WSLogView", &Make<WSLogView>},
            {L"WSNotificationCenter", &Make<WSNotificationCenter>},

            // 输入与选择
            {L"WSSearchBox", &Make<WSSearchBox>},
            {L"WSClearEdit", &Make<WSClearEdit>},
            {L"WSMultiSelect", &Make<WSMultiSelect>},
            {L"WSTagEdit", &Make<WSTagEdit>},
            {L"WSExpressionEdit", &Make<WSExpressionEdit>},
            {L"WSCommandPalette", &Make<WSCommandPalette>},
            {L"WSDateRangePicker", &Make<WSDateRangePicker>},
            {L"WSTimePicker", &Make<WSTimePicker>},

            // 图像与视口
            {L"WSImageViewer", &Make<WSImageViewer>},
            {L"WSImageGallery", &Make<WSImageGallery>},
            {L"WSRenderView", &Make<WSRenderView>},

            // 状态反馈
            {L"WSTaskProgress", &Make<WSTaskProgress>},
            {L"WSToast", &Make<WSToast>},
            {L"WSSpinner", &Make<WSSpinner>},
            {L"WSEmptyState", &Make<WSEmptyState>},
            {L"WSStatistic", &Make<WSStatistic>},
            {L"WSGauge", &Make<WSGauge>},
            {L"WSProgressRing", &Make<WSProgressRing>},
            {L"WSSparkline", &Make<WSSparkline>},

            // 颜色
            {L"WSColorPicker", &Make<WSColorPicker>},
            {L"WSColorRamp", &Make<WSColorRamp>},

            // 文件
            {L"WSFilePicker", &Make<WSFilePicker>},
            {L"WSDirectoryPicker", &Make<WSDirectoryPicker>},
            {L"WSFileDrop", &Make<WSFileDrop>},

            // 按钮与命令
            {L"WSButton", &Make<WSButton>},
            {L"WSIconButton", &Make<WSIconButton>},
            {L"WSToggleButton", &Make<WSToggleButton>},
            {L"WSSplitButton", &Make<WSSplitButton>},
            {L"WSButtonGroup", &Make<WSButtonGroup>},
            {L"WSMenuBar", &Make<WSMenuBar>},
            {L"WSHyperlink", &Make<WSHyperlink>},
            {L"WSRating", &Make<WSRating>},
            {L"WSPopup", &Make<WSPopup>},
            {L"WSMessageBox", &Make<WSMessageBox>},
            {L"WSDialog", &Make<WSDialog>},
            {L"WSPopover", &Make<WSPopover>},
            {L"WSTeachingTip", &Make<WSTeachingTip>},

            // 容器和状态
            {L"WSBadge", &Make<WSBadge>},
            {L"WSAvatar", &Make<WSAvatar>},
            {L"WSCard", &Make<WSCard>},
            {L"WSDivider", &Make<WSDivider>},
            {L"WSExpander", &Make<WSExpander>},
            {L"WSSkeleton", &Make<WSSkeleton>},
            {L"WSFormItem", &Make<WSFormItem>},
            {L"WSDrawer", &Make<WSDrawer>},
            {L"WSInfoBar", &Make<WSInfoBar>},
            {L"WSLoading", &Make<WSLoading>},
            {L"WSToolTip", &Make<WSToolTip>},

            // 输入与选择
            {L"WSAutoComplete", &Make<WSAutoComplete>},
            {L"WSTreeSelect", &Make<WSTreeSelect>},
            {L"WSCascader", &Make<WSCascader>},
            {L"WSMaskedEdit", &Make<WSMaskedEdit>},
            {L"WSIPAddressEdit", &Make<WSIPAddressEdit>},
            {L"WSHotkeyEdit", &Make<WSHotkeyEdit>},
            {L"WSUnitEdit", &Make<WSUnitEdit>},
            {L"WSCalendar", &Make<WSCalendar>},

            // 表单
            {L"WSForm", &Make<WSForm>},

            // 数据视图
            {L"WSTreeGrid", &Make<WSTreeGrid>},

            // 停靠与节点
            {L"WSDockManager", &Make<WSDockManager>},
            {L"WSNodeEditor", &Make<WSNodeEditor>},

            // 绝对定位画布
            {L"WSCanvasEditor", &Make<WSCanvasEditor>},

            // 文档与文件
            {L"WSCodeEditor", &Make<WSCodeEditor>},
            {L"WSDiffViewer", &Make<WSDiffViewer>},
            {L"WSReportViewer", &Make<WSReportViewer>},
            {L"WSFileExplorer", &Make<WSFileExplorer>},

            // 计划与视野
            {L"WSRuler", &Make<WSRuler>},
            {L"WSMinimap", &Make<WSMinimap>},
            {L"WSGanttChart", &Make<WSGanttChart>},

            // 图表
            {L"WSChart", &Make<WSChart>},
        };
        return entries;
    }
};

const std::vector<std::wstring>& WSWidget::Tags()
{
    static const auto tags = []
    {
        std::vector<std::wstring> result;
        for (const auto& entry : WSRegistry::Entries())
        {
            result.emplace_back(entry.name);
        }
        return result;
    }();
    return tags;
}

std::shared_ptr<WSWidget> WSWidget::Create(const std::wstring& type)
{
    for (const auto& entry : WSRegistry::Entries())
    {
        if (entry.name == type)
        {
            return entry.create();
        }
    }
    return {};
}
