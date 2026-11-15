#pragma once
#include "WindowGalleryTypes.h"
#include "WindowNavBarViewMode.h"
#include <QWidget>
#include <QModelIndex>
#include <QByteArray>
#include <QTimer>
#include <QStringList>
#include <QList>
class QStackedWidget;
class QTableView;
class QListView;
class QAbstractItemView;
class QHideEvent;
class WindowGalleryModel;
class WindowGalleryDelegate;
enum class GalleryAnchorType {
    None,
    SelectionInView,
    TopVisible
};
struct GalleryAnchorInfo {
    int row = -1;
    QString filePath;
    GalleryAnchorType type = GalleryAnchorType::None;
    bool isValid() const { return row >= 0 || !filePath.isEmpty(); }
};
class WindowGalleryWidget : public QWidget {
    Q_OBJECT
public:
    explicit WindowGalleryWidget(QWidget *parent = nullptr);
    ~WindowGalleryWidget() override = default;
    QString currentDirectory() const;
    int itemCount() const;
    PreviewViewMode currentViewMode() const { return m_currentMode; }
    QByteArray saveViewState() const;
    void restoreViewState(const QByteArray& state);
    WindowGalleryModel* model() const { return m_model; }
public slots:
    void loadDirectory(const QString& dirPath);
    void setViewMode(PreviewViewMode mode);
    void refresh();
    void triggerViewportUpdate();
signals:
    void directoryEntered(const QString& dirPath);
    void directoryLoaded(const QString& dirPath);
    void fileSelected(const QString& filePath);
    void fileDoubleClicked(const QString& filePath);
    void viewportChanged(int firstRow, int lastRow);
    void exportFolderRequested(const QString& dirPath);
    void visibilityChanged(bool visible);
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private slots:
    void onDoubleClicked(const QModelIndex &index);
    void onClicked(const QModelIndex &index);
    void onSelectionChanged();
    void showContextMenu(const QPoint &pos);
    void showHeaderContextMenu(const QPoint &pos);
    void onViewportDebounceTimeout();
private:
    void setupUi();
    void setupViews();
    void applyViewModeToListView(PreviewViewMode mode);
    void syncSelectionBetweenViews(QWidget *fromView, QWidget *toView);
    QModelIndex currentSelectedIndex() const;
    void calculateAndDispatchViewport();
    QAbstractItemView* getActiveItemView() const;
    GalleryAnchorInfo captureCurrentAnchor() const;
    void finalizeViewModeSwitch(const GalleryAnchorInfo& anchor);
    bool m_isViewModeTransitioning = false;
    PreviewViewMode m_currentMode = PreviewViewMode::LargeIcons;
    double m_listWheelRemainder = 0.0;
    double m_tableWheelRemainder = 0.0;
    QStackedWidget*                  m_stackedWidget = nullptr;
    QTableView*                      m_tableView     = nullptr;
    QListView*                       m_listView      = nullptr;
    WindowGalleryModel*              m_model         = nullptr;
    WindowGalleryDelegate*           m_delegate      = nullptr;
    QTimer                           m_viewportDebounceTimer;
};