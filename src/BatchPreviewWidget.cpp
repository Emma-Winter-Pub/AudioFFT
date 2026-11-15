#include "BatchPreviewWidget.h"
#include "WindowNavBarWidget.h"
#include "WindowDirTreeWidget.h"
#include "WindowGalleryWidget.h"
#include "BatchPreviewStreamingWidget.h"
#include "WindowInfoWidget.h"
#include "DockManager.h"
#include "DockWidget.h"
#include "DockAreaWidget.h"
#include "DockFloatingWidget.h"
#include "BPBS_SettingsWidget.h"
#include "BPBS_Processor.h"
#include "WindowGalleryModel.h"
#include <QVBoxLayout>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
BatchPreviewWidget::BatchPreviewWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    setupConnections();
    QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (defaultDir.isEmpty() || !QDir(defaultDir).exists()) {
        defaultDir = QDir::homePath();
    }
    loadDirectory(defaultDir);
}
BatchPreviewWidget::~BatchPreviewWidget() { }
void BatchPreviewWidget::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    m_navBarWidget = new WindowNavBarWidget(this);
    mainLayout->addWidget(m_navBarWidget);
    m_dockManager = new DockManager(this);
    mainLayout->addWidget(m_dockManager, 1);
    m_infoWidget = new WindowInfoWidget(this);
    mainLayout->addWidget(m_infoWidget);
    m_dirTreeWidget = new WindowDirTreeWidget(this);
    m_galleryWidget = new WindowGalleryWidget(this);
    m_viewerWidget = new BatchPreviewStreamingWidget(this);
    m_dirTreeDock = new DockWidget("DirTreeDock", tr("目录"), this);
    m_dirTreeDock->setWidget(m_dirTreeWidget);
    m_galleryDock = new DockWidget("GalleryDock", tr("文件列表"), this);
    m_galleryDock->setWidget(m_galleryWidget);
    m_viewerDock = new DockWidget("ViewerDock", tr("预览"), this);
    m_viewerDock->setWidget(m_viewerWidget);
    auto* galleryArea = m_dockManager->addDockWidget(DockArea::Invalid, m_galleryDock);
    m_dockManager->addDockWidget(DockArea::Left, m_dirTreeDock, galleryArea);
    m_dockManager->addDockWidget(DockArea::Right, m_viewerDock, galleryArea);
    m_defaultLayoutState = m_dockManager->saveState();
}
void BatchPreviewWidget::setupConnections() {
    connect(m_navBarWidget, &WindowNavBarWidget::directoryChanged, m_dirTreeWidget, &WindowDirTreeWidget::setCurrentDirectory);
    connect(m_navBarWidget, &WindowNavBarWidget::directoryChanged, m_galleryWidget, &WindowGalleryWidget::loadDirectory);
    connect(m_dirTreeWidget, &WindowDirTreeWidget::directorySelected, m_navBarWidget, &WindowNavBarWidget::setDirectory);
    connect(m_dirTreeWidget, &WindowDirTreeWidget::directorySelected, m_galleryWidget, &WindowGalleryWidget::loadDirectory);
    connect(m_galleryWidget, &WindowGalleryWidget::directoryEntered, m_navBarWidget, &WindowNavBarWidget::setDirectory);
    connect(m_galleryWidget, &WindowGalleryWidget::directoryEntered, m_dirTreeWidget, &WindowDirTreeWidget::setCurrentDirectory);
    connect(m_galleryWidget, &WindowGalleryWidget::directoryLoaded, this, &BatchPreviewWidget::updateGalleryTitle);
    connect(m_navBarWidget, &WindowNavBarWidget::viewModeChanged, m_galleryWidget, &WindowGalleryWidget::setViewMode);
    connect(m_navBarWidget, &WindowNavBarWidget::restoreLayoutRequested, this, &BatchPreviewWidget::restoreDefaultLayout);
    connect(m_galleryWidget, &WindowGalleryWidget::fileSelected, this, [this](const QString& filePath){
        if (!filePath.isEmpty()) {
            QFileInfo fi(filePath);
            qint64 bytes = fi.size();
            QString sizeStr;
            if (bytes >= 1024ULL * 1024 * 1024) sizeStr = QString::number(bytes / (1024.0 * 1024 * 1024.0), 'f', 3) + " GB";
            else if (bytes >= 1024ULL * 1024)   sizeStr = QString::number(bytes / (1024.0 * 1024.0), 'f', 3) + " MB";
            else if (bytes >= 1024ULL)          sizeStr = QString::number(bytes / 1024.0, 'f', 3) + " KB";
            else                                sizeStr = QString::number(bytes / 1.0, 'f', 0) + " B";
            QString infoText = QString("%1  (%2)")
                               .arg(QDir::toNativeSeparators(filePath))
                               .arg(sizeStr);
            m_infoWidget->setFileInfo(infoText);
            m_viewerWidget->loadFile(filePath);
        }
    });
    connect(m_dirTreeWidget, &WindowDirTreeWidget::exportFolderRequested, this, &BatchPreviewWidget::onExportFolderRequested);
    connect(m_galleryWidget, &WindowGalleryWidget::exportFolderRequested, this, &BatchPreviewWidget::onExportFolderRequested);
    m_galleryWidget->model()->setP1AssetProvider([this](const QString& path) -> BPBS_AssetPtr {
        if (!m_viewerWidget) return nullptr;
        BPBS_AssetPtr p1 = m_viewerWidget->getP1Asset();
        if (p1 && p1->filePath == path) return p1;
        return nullptr;
    });
    connect(m_viewerWidget, &BatchPreviewStreamingWidget::p1AssetGenerated,m_galleryWidget->model(), &WindowGalleryModel::onThumbnailReady);
}
void BatchPreviewWidget::setBPBSProcessor(BPBS_Processor* processor) {
    m_processor = processor;
    if (m_viewerWidget) {
        m_viewerWidget->setBPBSProcessor(m_processor);
    }
    if (m_processor && m_galleryWidget && m_galleryWidget->model()) {
        m_galleryWidget->model()->setCache(&m_processor->cache());
        m_galleryWidget->model()->setProcessor(m_processor);
        connect(m_processor, &BPBS_Processor::thumbnailReady, m_galleryWidget->model(), &WindowGalleryModel::onThumbnailReady);
        connect(m_galleryWidget, &WindowGalleryWidget::viewportChanged, m_processor, &BPBS_Processor::requestViewportUpdate);
        connect(m_processor, &BPBS_Processor::metadataReady, m_galleryWidget->model(), &WindowGalleryModel::applyProbedMetadata);
        connect(m_processor, &BPBS_Processor::fileNotAudio, m_galleryWidget->model(), &WindowGalleryModel::markNotAudio);
        connect(m_galleryWidget, &WindowGalleryWidget::visibilityChanged, m_processor, &BPBS_Processor::setMetadataProbingPaused);
        m_galleryWidget->triggerViewportUpdate();
    }
}
void BatchPreviewWidget::onExportFolderRequested(const QString& dirPath) {
    if (dirPath.isEmpty() || !m_viewerWidget) return;
    BPBS_Settings initialSettings = m_viewerWidget->getCurrentExportSettings();
    initialSettings.inputPath = dirPath;
    initialSettings.outputPath = dirPath + "_Export";
    BPBS_SettingsWidget dlg(initialSettings, this);
    if (dlg.exec() == QDialog::Accepted) {
        BPBS_Settings exportSettings = dlg.getSettings();
        m_viewerWidget->startExport(exportSettings);
    }
}
void BatchPreviewWidget::updateGalleryTitle(const QString& dirPath) {
    if (!m_galleryDock) return;
    if (dirPath.isEmpty()) {
        m_galleryDock->setTabText(tr("文件列表"));
        return;
    }
    QDir dir(dirPath);
    QString name = dir.dirName();
    if (name.isEmpty()) {
        name = QDir::toNativeSeparators(dir.absolutePath());
    }
    m_galleryDock->setTabText(name);
    if (auto* fw = qobject_cast<DockFloatingWidget*>(m_galleryDock->window())) {
        fw->updateWindowTitle();
    }
}
void BatchPreviewWidget::loadDirectory(const QString& dirPath) {
    if (m_navBarWidget) {
        m_navBarWidget->setDirectory(dirPath);
    }
}
void BatchPreviewWidget::restoreDefaultLayout() {
    if (m_dockManager && !m_defaultLayoutState.isEmpty()) {
        m_dockManager->restoreState(m_defaultLayoutState);
    }
}