#pragma once
#include "WindowNavBarViewMode.h"
#include <QWidget>
#include <QStringList>
class WindowNavBarButtons;
class WindowNavBarPathBar;
class WindowNavBarViewMode;
class WindowNavBarWidget : public QWidget {
    Q_OBJECT
public:
    explicit WindowNavBarWidget(QWidget *parent = nullptr);
    ~WindowNavBarWidget() override = default;
    QString currentDirectory() const { return m_currentPath; }
    PreviewViewMode currentViewMode() const;
public slots:
    void setDirectory(const QString& path);
    void setViewMode(PreviewViewMode mode);
    void refresh();
signals:
    void directoryChanged(const QString& dirPath);
    void viewModeChanged(PreviewViewMode mode);
    void restoreLayoutRequested();
private slots:
    void onBackRequested();
    void onForwardRequested();
    void onUpRequested();
    void onDownRequested();
    void onPathNavigateRequested(const QString& path);
private:
    void setupUi();
    void setupConnections();
    void navigateTo(const QString& path, bool recordHistory = true);
    void updateNavigationStates();
    QString probeFirstSubfolder(const QString& path) const;
    WindowNavBarButtons* m_navButtons = nullptr;
    WindowNavBarPathBar*    m_pathBar    = nullptr;
    WindowNavBarViewMode*   m_viewMode   = nullptr;
    QString m_currentPath;
    QString m_firstSubfolderPath;
    QStringList m_historyStack;
    int         m_historyIndex = -1;
};