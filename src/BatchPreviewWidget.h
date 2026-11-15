#pragma once
#include <QWidget>
#include <QByteArray>
class DockManager;
class DockWidget;
class WindowNavBarWidget;
class WindowDirTreeWidget;
class WindowGalleryWidget;
class BatchPreviewStreamingWidget;
class WindowInfoWidget;
class BPBS_Processor;
class BatchPreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit BatchPreviewWidget(QWidget *parent = nullptr);
    ~BatchPreviewWidget() override;
    void loadDirectory(const QString& dirPath);
    BatchPreviewStreamingWidget* getStreamingWidget() const { return m_viewerWidget; }
    WindowGalleryWidget* getGalleryWidget() const { return m_galleryWidget; }
    void setBPBSProcessor(BPBS_Processor* processor);
public slots:
    void restoreDefaultLayout();
private slots:
    void onExportFolderRequested(const QString& dirPath);
    void updateGalleryTitle(const QString& dirPath);
private:
    void setupUi();
    void setupConnections();
    WindowNavBarWidget* m_navBarWidget = nullptr;
    WindowInfoWidget* m_infoWidget = nullptr;
    DockManager* m_dockManager = nullptr;
    WindowDirTreeWidget* m_dirTreeWidget = nullptr;
    DockWidget* m_dirTreeDock = nullptr;
    WindowGalleryWidget* m_galleryWidget = nullptr;
    DockWidget* m_galleryDock = nullptr;
    BatchPreviewStreamingWidget* m_viewerWidget = nullptr;
    DockWidget* m_viewerDock = nullptr;
    QByteArray m_defaultLayoutState;
    BPBS_Processor* m_processor = nullptr;
};