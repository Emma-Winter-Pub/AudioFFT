#include "WindowNavBarWidget.h"
#include "WindowNavBarButtons.h"
#include "WindowNavBarPathBar.h"
#include "WindowNavBarViewMode.h"
#include <QHBoxLayout>
#include <QDir>
#include <QFileInfo>
WindowNavBarWidget::WindowNavBarWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    setupConnections();
}
void WindowNavBarWidget::setupUi() {
    setFixedHeight(28);
    setStyleSheet(R"(
        WindowNavBarWidget {
            background-color: #3B4453;
            border-bottom: none;
        }
    )");
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(4);
    m_navButtons = new WindowNavBarButtons(this);
    layout->addWidget(m_navButtons, 0, Qt::AlignVCenter);
    m_pathBar = new WindowNavBarPathBar(this);
    layout->addWidget(m_pathBar, 1, Qt::AlignVCenter);
    m_viewMode = new WindowNavBarViewMode(this);
    layout->addWidget(m_viewMode, 0, Qt::AlignVCenter);
}
void WindowNavBarWidget::setupConnections() {
    connect(m_navButtons, &WindowNavBarButtons::backRequested,    this, &WindowNavBarWidget::onBackRequested);
    connect(m_navButtons, &WindowNavBarButtons::forwardRequested, this, &WindowNavBarWidget::onForwardRequested);
    connect(m_navButtons, &WindowNavBarButtons::upRequested,      this, &WindowNavBarWidget::onUpRequested);
    connect(m_navButtons, &WindowNavBarButtons::downRequested,    this, &WindowNavBarWidget::onDownRequested);
    connect(m_pathBar, &WindowNavBarPathBar::pathNavigateRequested, this, &WindowNavBarWidget::onPathNavigateRequested);
    connect(m_viewMode, &WindowNavBarViewMode::viewModeChanged,       this, &WindowNavBarWidget::viewModeChanged);
    connect(m_viewMode, &WindowNavBarViewMode::restoreLayoutRequested, this, &WindowNavBarWidget::restoreLayoutRequested);
}
PreviewViewMode WindowNavBarWidget::currentViewMode() const {
    return m_viewMode ? m_viewMode->currentViewMode() : PreviewViewMode::LargeIcons;
}
void WindowNavBarWidget::setViewMode(PreviewViewMode mode) {
    if (m_viewMode) {
        m_viewMode->setViewMode(mode);
    }
}
void WindowNavBarWidget::setDirectory(const QString& path) {
    navigateTo(path, true);
}
void WindowNavBarWidget::refresh() {
    if (!m_currentPath.isEmpty()) {
        navigateTo(m_currentPath, false);
    }
}
void WindowNavBarWidget::onPathNavigateRequested(const QString& path) {
    navigateTo(path, true);
}
void WindowNavBarWidget::onBackRequested() {
    if (m_historyIndex > 0) {
        m_historyIndex--;
        navigateTo(m_historyStack[m_historyIndex], false);
    }
}
void WindowNavBarWidget::onForwardRequested() {
    if (m_historyIndex >= 0 && m_historyIndex < m_historyStack.size() - 1) {
        m_historyIndex++;
        navigateTo(m_historyStack[m_historyIndex], false);
    }
}
void WindowNavBarWidget::onUpRequested() {
    if (m_currentPath.isEmpty()) return;
    QDir dir(m_currentPath);
    if (dir.cdUp()) {
        QString parentPath = QDir::cleanPath(dir.absolutePath());
        parentPath.replace('\\', '/');
        navigateTo(parentPath, true);
    }
}
void WindowNavBarWidget::onDownRequested() {
    if (!m_firstSubfolderPath.isEmpty() && QDir(m_firstSubfolderPath).exists()) {
        navigateTo(m_firstSubfolderPath, true);
    }
}
void WindowNavBarWidget::navigateTo(const QString& rawPath, bool recordHistory) {
    if (rawPath.isEmpty()) return;
    QString cleanPath = QDir::cleanPath(rawPath);
    cleanPath.replace('\\', '/');
    QDir dir(cleanPath);
    if (!dir.exists()) return;
    if (recordHistory) {
        if (m_historyIndex >= 0 && m_historyIndex < m_historyStack.size() - 1) {
            while (m_historyStack.size() > m_historyIndex + 1) {
                m_historyStack.removeLast();
            }
        }
        if (m_historyStack.isEmpty() || m_historyStack.last() != cleanPath) {
            m_historyStack.append(cleanPath);
            m_historyIndex = m_historyStack.size() - 1;
        }
    }
    m_currentPath = cleanPath;
    m_pathBar->setCurrentPath(m_currentPath);
    updateNavigationStates();
    emit directoryChanged(m_currentPath);
}
QString WindowNavBarWidget::probeFirstSubfolder(const QString& path) const {
    if (path.isEmpty()) return QString();
    QDir dir(path);
    if (!dir.exists()) return QString();
    QStringList subDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    if (!subDirs.isEmpty()) {
        QString subPath = dir.filePath(subDirs.first());
        subPath = QDir::cleanPath(subPath);
        subPath.replace('\\', '/');
        return subPath;
    }
    return QString();
}
void WindowNavBarWidget::updateNavigationStates() {
    bool canBack = (m_historyIndex > 0);
    bool canForward = (m_historyIndex >= 0 && m_historyIndex < m_historyStack.size() - 1);
    m_navButtons->setCanGoBack(canBack);
    m_navButtons->setCanGoForward(canForward);
    bool canUp = false;
    if (!m_currentPath.isEmpty()) {
        QDir dir(m_currentPath);
        if (dir.cdUp()) {
            QString parentPath = QDir::cleanPath(dir.absolutePath());
            parentPath.replace('\\', '/');
            canUp = (parentPath != m_currentPath && QDir(parentPath).exists());
        }
    }
    m_navButtons->setCanGoUp(canUp);
    m_firstSubfolderPath = probeFirstSubfolder(m_currentPath);
    bool canDown = !m_firstSubfolderPath.isEmpty();
    m_navButtons->setCanGoDown(canDown);
}