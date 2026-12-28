#pragma once
#include "duilib/Widgets/WSControls.h"
#include <array>
#include <iterator>
#include <stdexcept>

class WSGalleryData final
{
  public:
    using WSLookup = std::function<std::shared_ptr<WSWidget>(const std::wstring&)>;
    void Bind(WSLookup find);

  private:
    WSLookup find_;
    enum WSPage
    {
        Overview,
        Charts,
        Workspace,
        Tables,
        Values,
        Inputs,
        Commands,
        Feedback,
        Images,
        Files,
        Styles,
        Forms,
        Models,
        Nodes,
        Icons,
        Documents,
        Schedule
    };
    int page_ = Overview;
    std::vector<std::wstring> icons_;
    std::vector<NimRect> iconCells_;
    int iconStart_ = 0;
    int iconPage_ = 1;
    int nodeSerial_ = 0;
    std::shared_ptr<WSTableModel> records_;
    std::vector<WSConnection> subscriptions_;
    bool cpp_ = false;
    bool photosReady_ = false;
    std::array<WSViewer::WSImage, 3> previews_;
    std::array<bool, 3> openTabs_{true, true, true};
    std::wstring event_ = L"拖动滑块，查看图表和进度如何同步更新";
    NimRect copyArea_{};
    double phase_ = 0;
    uint32_t waveColor_ = 0xff21cbc9;
    bool cancelled_ = false;
    std::vector<WSTable::WSRow> recentPaths_;

    template <class T = WSWidget> std::shared_ptr<T> Get(const wchar_t* name) const
    {
        auto item = std::dynamic_pointer_cast<T>(find_(name));
        if (!item)
        {
            throw std::runtime_error("WSGallery control missing or has the wrong type");
        }
        return item;
    }

    void BindRenderer();
    void BindCatalog();
    void Show(int page);
    void SetMode(int mode);
    void PrepareExamples();
    void SelectPreview(int index);
    void Notify(std::wstring message);
    void DrawCode(NimCanvas& painter, NimRect area);
    void CopyCode();
    std::wstring Example() const;
    void BindExtensions();
    void BindModels();
    void BindIcons();
    void BindDocuments();
    void BindSchedule();
    void UpdateNodes();
    void BindCharts();
    void UpdateChart(bool quick);
    void BindTable();
    void BindFiles();
    void RecordPath(const std::wstring& source, const std::wstring& path);
    void BindInputs();
    void BindWorkspace();
    void Arrange(int mode);
    void BindImages();
    void BindFeedback();
    void Progress(int value);
    void SetViewTransform(int command);
    void DrawWaves(NimCanvas& painter, NimRect area);
};
