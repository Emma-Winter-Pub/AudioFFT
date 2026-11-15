#include "WindowGalleryWidget.h"
#include "WindowGalleryModel.h"
#include "WindowGalleryDelegate.h"
#include "WindowGalleryHeaderView.h"
#include "GalleryColumnManager.h"
#include <QVBoxLayout>
#include <QStackedWidget>
#include <QTableView>
#include <QListView>
#include <QHeaderView>
#include <QMenu>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QKeyEvent>
#include <QProcess>
#include <QFileInfo>
#include <QScrollBar>
#include <QShowEvent>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>
WindowGalleryWidget::WindowGalleryWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
}
void WindowGalleryWidget::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    m_stackedWidget = new QStackedWidget(this);
    m_model = new WindowGalleryModel(this);
    m_delegate = new WindowGalleryDelegate(this);
    setupViews();
    mainLayout->addWidget(m_stackedWidget);
    setViewMode(PreviewViewMode::LargeIcons);
    m_viewportDebounceTimer.setSingleShot(true);
    m_viewportDebounceTimer.setInterval(500);
    connect(&m_viewportDebounceTimer, &QTimer::timeout, this, &WindowGalleryWidget::onViewportDebounceTimeout);
    connect(m_tableView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        if (m_isViewModeTransitioning) return;
        m_viewportDebounceTimer.start(500);
    });
    connect(m_listView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        if (m_isViewModeTransitioning) return;
        m_viewportDebounceTimer.start(500);
    });
    connect(m_listView->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        if (m_isViewModeTransitioning) return;
        m_viewportDebounceTimer.start(500);
    });
    connect(m_model, &WindowGalleryModel::directoryLoaded, this, [this](const QString& dirPath, int itemCount) {
        Q_UNUSED(itemCount);
        m_viewportDebounceTimer.start(10);
        emit directoryLoaded(dirPath);
    });
    connect(m_model, &QAbstractItemModel::modelReset, this, [this]() {
        m_viewportDebounceTimer.start(50);
    });
}
void WindowGalleryWidget::setupViews() {
    QString commonStyle = R"(
        QAbstractItemView {
            background-color: rgb(78, 90, 110);
            color: rgb(217, 217, 217);
            font-size: 9pt;
            border: none;
            outline: none;
        }
        QAbstractItemView::item {
            border: none;
            padding: 0px;
        }
        QScrollBar:vertical, QScrollBar:horizontal {
            background: rgb(34, 41, 51);
        }
        QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
            background: rgb(78, 90, 110);
            border-radius: 4px;
        }
    )";
    m_tableView = new QTableView(m_stackedWidget);
    m_tableView->setModel(m_model);
    m_tableView->setItemDelegate(m_delegate);
    m_tableView->setStyleSheet(commonStyle + R"(
        QHeaderView {
            background-color: rgb(78, 90, 110);
            border: none;
        }
        QHeaderView::section {
            background-color: rgb(78, 90, 110);
            color: rgb(217, 217, 217);
            padding: 2px 6px;
            border: none;
            border-right: 1px solid #2B333E;
            font-size: 9pt;
            font-weight: normal;
        }
        QHeaderView::section:hover {
            background-color: rgb(95, 110, 135);
        }
        QHeaderView::section:last {
            border-right: 1px solid #2B333E;
        }
    )");
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableView->setShowGrid(false);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->verticalHeader()->setDefaultSectionSize(22);
    m_tableView->setSortingEnabled(true);
    m_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tableView->installEventFilter(this);
    m_tableView->setMouseTracking(true);
    m_tableView->setProperty("hoveredRow", -1);
    connect(m_tableView, &QAbstractItemView::entered, this, [this](const QModelIndex &index){
        if (m_tableView->property("hoveredRow").toInt() != index.row()) {
            m_tableView->setProperty("hoveredRow", index.row());
            m_tableView->viewport()->update();
        }
    });
    m_tableView->viewport()->installEventFilter(this);
    WindowGalleryHeaderView* header = new WindowGalleryHeaderView(Qt::Horizontal, m_tableView);
    m_tableView->setHorizontalHeader(header);
    header->setFixedHeight(24);
    header->setSortIndicatorShown(true);
    header->setSectionsClickable(true);
    header->setSectionsMovable(true);
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QHeaderView::customContextMenuRequested, this, &WindowGalleryWidget::showHeaderContextMenu);
    connect(header, &WindowGalleryHeaderView::configMenuRequested, this, [this, header](int logicalIndex, const QPoint& globalPos) {
        GalleryColumnType colType = static_cast<GalleryColumnType>(logicalIndex);
        if (QMenu* menu = GalleryColumnManager::instance().createConfigMenu(colType, this)) {
            menu->setAttribute(Qt::WA_DeleteOnClose);
            menu->popup(globalPos);
        }
    });
    connect(&GalleryColumnManager::instance(), &GalleryColumnManager::columnFormatChanged, this, [this](GalleryColumnType colType) {
        if (m_model && m_model->itemCount() > 0) {
            int col = static_cast<int>(colType);
            emit m_model->dataChanged(m_model->index(0, col), m_model->index(m_model->rowCount() - 1, col), {Qt::DisplayRole});
        }
    });
    for (int i = 0; i < static_cast<int>(GalleryColumnType::ColumnCount); ++i) {
        header->setSectionResizeMode(i, QHeaderView::Interactive);
    }
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Name), 250);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::DateModified), 140);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Type), 120);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Size), 90);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::DateCreated), 140);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::FolderPath), 180);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Duration), 80);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Bitrate), 90);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::SampleRate), 90);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::BitDepth), 70);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Channels), 60);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Codec), 80);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Title), 150);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Artist), 150);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Album), 150);
    m_tableView->setColumnWidth(static_cast<int>(GalleryColumnType::Track), 60);
    header->setSectionHidden(static_cast<int>(GalleryColumnType::DateCreated), true);
    header->setSectionHidden(static_cast<int>(GalleryColumnType::FolderPath), true);
    header->setSectionHidden(static_cast<int>(GalleryColumnType::Channels), true);
    header->setSectionHidden(static_cast<int>(GalleryColumnType::Track), true);
    m_listView = new QListView(m_stackedWidget);
    m_listView->setModel(m_model);
    m_listView->setItemDelegate(m_delegate);
    m_listView->setStyleSheet(commonStyle);
    m_listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_listView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_listView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_listView->installEventFilter(this);
    m_listView->viewport()->installEventFilter(this);
    m_stackedWidget->addWidget(m_tableView);
    m_stackedWidget->addWidget(m_listView);
    connect(m_tableView, &QTableView::doubleClicked, this, &WindowGalleryWidget::onDoubleClicked);
    connect(m_listView,  &QListView::doubleClicked,  this, &WindowGalleryWidget::onDoubleClicked);
    connect(m_tableView, &QTableView::clicked, this, &WindowGalleryWidget::onClicked);
    connect(m_listView,  &QListView::clicked,  this, &WindowGalleryWidget::onClicked);
    connect(m_tableView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &WindowGalleryWidget::onSelectionChanged);
    connect(m_listView->selectionModel(),  &QItemSelectionModel::selectionChanged, this, &WindowGalleryWidget::onSelectionChanged);
    connect(m_tableView, &QTableView::customContextMenuRequested, this, &WindowGalleryWidget::showContextMenu);
    connect(m_listView,  &QListView::customContextMenuRequested,  this, &WindowGalleryWidget::showContextMenu);
}
QByteArray WindowGalleryWidget::saveViewState() const {
    if (m_tableView && m_tableView->horizontalHeader()) {
        return m_tableView->horizontalHeader()->saveState();
    }
    return QByteArray();
}
void WindowGalleryWidget::restoreViewState(const QByteArray& state) {
    if (!state.isEmpty() && m_tableView && m_tableView->horizontalHeader()) {
        m_tableView->horizontalHeader()->restoreState(state);
    }
}
QString WindowGalleryWidget::currentDirectory() const {
    return m_model ? m_model->currentDirectory() : QString();
}
int WindowGalleryWidget::itemCount() const {
    return m_model ? m_model->itemCount() : 0;
}
void WindowGalleryWidget::loadDirectory(const QString& dirPath) {
    if (m_model) {
        m_model->loadDirectory(dirPath);
    }
}
void WindowGalleryWidget::refresh() {
    if (m_model) {
        m_model->refresh();
    }
}
void WindowGalleryWidget::triggerViewportUpdate() {
    m_viewportDebounceTimer.start(10);
}
void WindowGalleryWidget::setViewMode(PreviewViewMode mode) {
    bool isDetails = (mode == PreviewViewMode::Details);
    QWidget* targetWidget = isDetails ? static_cast<QWidget*>(m_tableView) : static_cast<QWidget*>(m_listView);
    if (m_currentMode == mode && m_stackedWidget->currentWidget() == targetWidget) {
        return;
    }
    m_viewportDebounceTimer.stop();
    m_listWheelRemainder = 0.0;
    m_tableWheelRemainder = 0.0;
    GalleryAnchorInfo anchor = captureCurrentAnchor();
    m_isViewModeTransitioning = true;
    PreviewViewMode oldMode = m_currentMode;
    m_currentMode = mode;
    m_delegate->setViewMode(mode);
    if (isDetails) {
        if (oldMode != PreviewViewMode::Details) {
            syncSelectionBetweenViews(m_listView, m_tableView);
        }
        m_stackedWidget->setCurrentWidget(m_tableView);
        m_tableView->doItemsLayout();
    } else {
        applyViewModeToListView(mode);
        if (oldMode == PreviewViewMode::Details) {
            syncSelectionBetweenViews(m_tableView, m_listView);
        }
        m_stackedWidget->setCurrentWidget(m_listView);
        m_listView->doItemsLayout();
    }
    QTimer::singleShot(0, this, [this, anchor]() {
        finalizeViewModeSwitch(anchor);
    });
}
void WindowGalleryWidget::applyViewModeToListView(PreviewViewMode mode) {
    m_listView->setUniformItemSizes(true);
    m_listView->setWordWrap(false);
    m_listView->setMovement(QListView::Static);
    m_listView->setResizeMode(QListView::Adjust);
    m_listView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_listView->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    switch (mode) {
        case PreviewViewMode::ExtraLargeIcons:
            m_listView->setGridSize(QSize(270, 290));
            m_listView->setFlow(QListView::LeftToRight);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::LargeIcons:
            m_listView->setGridSize(QSize(130, 135));
            m_listView->setFlow(QListView::LeftToRight);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::MediumIcons:
            m_listView->setGridSize(QSize(95, 95));
            m_listView->setFlow(QListView::LeftToRight);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::Tiles:
            m_listView->setGridSize(QSize(240, 48));
            m_listView->setFlow(QListView::LeftToRight);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::SmallIcons:
            m_listView->setGridSize(QSize(180, 22));
            m_listView->setFlow(QListView::LeftToRight);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::List:
            m_listView->setGridSize(QSize(200, 22));
            m_listView->setFlow(QListView::TopToBottom);
            m_listView->setWrapping(true);
            break;
        case PreviewViewMode::Content:
            m_listView->setGridSize(QSize(0, 52));
            m_listView->setFlow(QListView::TopToBottom);
            m_listView->setWrapping(false);
            break;
        default:
            break;
    }
    m_listView->doItemsLayout();
}
void WindowGalleryWidget::syncSelectionBetweenViews(QWidget *fromView, QWidget *toView) {
    auto* fromItemView = qobject_cast<QAbstractItemView*>(fromView);
    auto* toItemView = qobject_cast<QAbstractItemView*>(toView);
    if (!fromItemView || !toItemView) return;
    QModelIndex cur = fromItemView->currentIndex();
    if (cur.isValid()) {
        QModelIndex mapped = m_model->index(cur.row(), 0);
        toItemView->setCurrentIndex(mapped);
    }
}
QModelIndex WindowGalleryWidget::currentSelectedIndex() const {
    if (m_currentMode == PreviewViewMode::Details) {
        return m_tableView->currentIndex();
    }
    return m_listView->currentIndex();
}
void WindowGalleryWidget::onClicked(const QModelIndex &index) {
    if (!index.isValid()) return;
    GalleryItemData item = m_model->galleryItem(index);
    if (!item.isDirectory && !item.absolutePath.isEmpty()) {
        emit fileSelected(item.absolutePath);
    }
}
void WindowGalleryWidget::onDoubleClicked(const QModelIndex &index) {
    if (!index.isValid()) return;
    GalleryItemData item = m_model->galleryItem(index);
    if (item.isDirectory) {
        emit directoryEntered(item.absolutePath);
    } else if (!item.absolutePath.isEmpty()) {
        emit fileSelected(item.absolutePath);
        emit fileDoubleClicked(item.absolutePath);
    }
}
void WindowGalleryWidget::onSelectionChanged() {
    QModelIndex index = currentSelectedIndex();
    if (index.isValid()) {
        GalleryItemData item = m_model->galleryItem(index);
        if (!item.isDirectory && !item.absolutePath.isEmpty()) {
            emit fileSelected(item.absolutePath);
        }
    }
}
void WindowGalleryWidget::showHeaderContextMenu(const QPoint &pos) {
    QHeaderView* header = m_tableView->horizontalHeader();
    if (!header) return;
    QMenu menu(this);
    menu.setStyleSheet(R"(
        QMenu {
            background-color: #3B4453;
            border: 1px solid #1C222B;
        }
        QMenu::item {
            color: #D9D9D9;
            padding: 4px 24px 4px 24px;
            font-size: 9pt;
        }
        QMenu::item:selected {
            background-color: #4A90E2;
            color: #FFFFFF;
        }
    )");
    QAction* actMultiSort = menu.addAction(tr("启用多重排序"));
    actMultiSort->setCheckable(true);
    actMultiSort->setChecked(m_model->isMultiSortEnabled());
    menu.addSeparator();
    for (int i = 0; i < m_model->columnCount(); ++i) {
        QString colName = m_model->headerData(i, Qt::Horizontal).toString();
        QAction* action = menu.addAction(colName);
        action->setCheckable(true);
        action->setChecked(!header->isSectionHidden(i));
        action->setData(i);
        if (i == static_cast<int>(GalleryColumnType::Name)) {
            action->setEnabled(false);
        }
    }
    QAction* selectedAction = menu.exec(header->mapToGlobal(pos));
    if (selectedAction) {
        if (selectedAction == actMultiSort) {
            bool enabled = actMultiSort->isChecked();
            m_model->setMultiSortEnabled(enabled);
            int sortCol = header->sortIndicatorSection();
            Qt::SortOrder sortOrd = header->sortIndicatorOrder();
            m_model->sort(sortCol, sortOrd);
            header->viewport()->update();
        } else {
            int col = selectedAction->data().toInt();
            header->setSectionHidden(col, !selectedAction->isChecked());
        }
    }
}
void WindowGalleryWidget::onViewportDebounceTimeout() {
    if (m_isViewModeTransitioning) return;
    calculateAndDispatchViewport();
}
void WindowGalleryWidget::calculateAndDispatchViewport() {
    if (m_isViewModeTransitioning) return;
    if (!m_model || m_model->itemCount() == 0) return;
    const int totalCount = m_model->itemCount();
    int firstRow = -1;
    int lastRow = -1;
    if (m_currentMode == PreviewViewMode::Details) {
        QRect vpRect = m_tableView->viewport()->rect();
        firstRow = m_tableView->rowAt(vpRect.top());
        if (firstRow == -1) {
            firstRow = m_tableView->rowAt(vpRect.top() + 10);
        }
        lastRow = m_tableView->rowAt(vpRect.bottom());
        if (lastRow == -1) {
            lastRow = totalCount - 1;
        }
    } else {
        QRect vpRect = m_listView->viewport()->rect();
        for (int y = vpRect.top() + 5; y <= vpRect.top() + 100 && firstRow == -1; y += 15) {
            for (int x = vpRect.left() + 5; x <= vpRect.right() - 5; x += 30) {
                QModelIndex idx = m_listView->indexAt(QPoint(x, y));
                if (idx.isValid()) {
                    if (firstRow == -1 || idx.row() < firstRow) {
                        firstRow = idx.row();
                    }
                }
            }
        }
        for (int y = vpRect.bottom() - 5; y >= vpRect.top() + 5 && lastRow == -1; y -= 15) {
            for (int x = vpRect.right() - 5; x >= vpRect.left() + 5; x -= 30) {
                QModelIndex idx = m_listView->indexAt(QPoint(x, y));
                if (idx.isValid()) {
                    if (lastRow == -1 || idx.row() > lastRow) {
                        lastRow = idx.row();
                    }
                }
            }
        }
    }
    if (firstRow == -1) firstRow = 0;
    if (lastRow == -1) lastRow = totalCount - 1;
    firstRow = std::max(0, std::min(firstRow, totalCount - 1));
    lastRow = std::max(firstRow, std::min(lastRow, totalCount - 1));
    emit viewportChanged(firstRow, lastRow);
}
QAbstractItemView* WindowGalleryWidget::getActiveItemView() const {
    if (m_currentMode == PreviewViewMode::Details) {
        return m_tableView;
    }
    return m_listView;
}
GalleryAnchorInfo WindowGalleryWidget::captureCurrentAnchor() const {
    GalleryAnchorInfo anchor;
    QAbstractItemView* view = getActiveItemView();
    if (!view || !m_model || m_model->itemCount() == 0) {
        return anchor;
    }
    QRect vpRect = view->viewport()->rect();
    QModelIndex curIdx = view->currentIndex();
    if (curIdx.isValid()) {
        QRect visualR = view->visualRect(curIdx);
        if (visualR.isValid() && visualR.intersects(vpRect)) {
            anchor.row = curIdx.row();
            anchor.filePath = m_model->galleryItem(curIdx).absolutePath;
            anchor.type = GalleryAnchorType::SelectionInView;
            return anchor;
        }
    }
    int probeY = vpRect.top() + 8;
    int startX = vpRect.left() + 8;
    int endX = vpRect.right() - 8;
    int stepX = 20;
    QModelIndex topIdx;
    for (int x = startX; x <= endX; x += stepX) {
        QModelIndex found = view->indexAt(QPoint(x, probeY));
        if (found.isValid()) {
            topIdx = found;
            break;
        }
    }
    if (!topIdx.isValid()) {
        for (int y = probeY + 15; y <= std::min(vpRect.bottom(), probeY + 80); y += 15) {
            for (int x = startX; x <= endX; x += stepX) {
                QModelIndex found = view->indexAt(QPoint(x, y));
                if (found.isValid()) {
                    topIdx = found;
                    break;
                }
            }
            if (topIdx.isValid()) break;
        }
    }
    if (topIdx.isValid()) {
        anchor.row = topIdx.row();
        anchor.filePath = m_model->galleryItem(topIdx).absolutePath;
        anchor.type = GalleryAnchorType::TopVisible;
        return anchor;
    }
    return anchor;
}
void WindowGalleryWidget::showContextMenu(const QPoint &pos) {
    QWidget* activeView = (m_currentMode == PreviewViewMode::Details) ? static_cast<QWidget*>(m_tableView) : static_cast<QWidget*>(m_listView);
    QAbstractItemView* itemView = qobject_cast<QAbstractItemView*>(activeView);
    if (!itemView) return;
    QModelIndex index = itemView->indexAt(pos);
    GalleryItemData item;
    if (index.isValid()) {
        item = m_model->galleryItem(index);
    }
    QMenu menu(this);
    menu.setStyleSheet(R"(
        QMenu {
            background-color: #3B4453;
            border: 1px solid #1C222B;
        }
        QMenu::item {
            color: #D9D9D9;
            padding: 4px 20px;
            font-size: 9pt;
        }
        QMenu::item:selected {
            background-color: #4A90E2;
            color: #FFFFFF;
        }
        QMenu::separator {
            height: 1px;
            background-color: #2B333E;
            margin: 2px 4px;
        }
    )");
    QAction* actOpen = nullptr;
    QAction* actOpenInExplorer = nullptr;
    QAction* actCopyPath = nullptr;
    if (index.isValid()) {
        if (item.isDirectory) {
            actOpen = menu.addAction(tr("进入文件夹"));
        } else {
            actOpen = menu.addAction(tr("在频谱显示器中打开"));
        }
        actOpenInExplorer = menu.addAction(tr("在文件资源管理器中定位"));
        actCopyPath = menu.addAction(tr("复制路径"));
        menu.addSeparator();
    }
    QAction* actExportFolder = menu.addAction(tr("导出此文件夹的所有频谱图"));
    menu.addSeparator();
    QAction* actRefresh = menu.addAction(tr("刷新"));
    QPoint globalPos = itemView->viewport()->mapToGlobal(pos);
    QAction* selectedAction = menu.exec(globalPos);
    if (!selectedAction) return;
    if (selectedAction == actOpen) {
        onDoubleClicked(index);
    } else if (selectedAction == actOpenInExplorer) {
#if defined(Q_OS_WIN)
        QProcess::startDetached("explorer.exe", QStringList() << "/select," << QDir::toNativeSeparators(item.absolutePath));
#elif defined(Q_OS_MAC)
        QProcess::startDetached("open", QStringList() << "-R" << item.absolutePath);
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(item.absolutePath).absolutePath()));
#endif
    } else if (selectedAction == actCopyPath) {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(item.absolutePath));
    } else if (selectedAction == actExportFolder) {
        emit exportFolderRequested(currentDirectory());
    } else if (selectedAction == actRefresh) {
        refresh();
    }
}
bool WindowGalleryWidget::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::Wheel && (watched == m_listView->viewport() || watched == m_tableView->viewport())) {
        auto* we = static_cast<QWheelEvent*>(event);
        if (we->modifiers() & Qt::ControlModifier) {
            return false;
        }
        int deltaY = we->angleDelta().y();
        if (deltaY == 0) {
            return false;
        }
        int wheelLines = QApplication::wheelScrollLines();
        if (watched == m_tableView->viewport()) {
            QScrollBar* vBar = m_tableView->verticalScrollBar();
            if (!vBar || vBar->maximum() <= vBar->minimum()) {
                return false;
            }
            double stepUnits = 0.0;
            if (wheelLines < 0) {
                stepUnits = (-static_cast<double>(deltaY) / 120.0) * vBar->pageStep();
            } else {
                int effectiveLines = std::max(1, wheelLines);
                int rowH = std::max(1, m_tableView->verticalHeader()->defaultSectionSize());
                int vpH = m_tableView->viewport()->height();
                int maxRowsByThird = std::max(1, (vpH / 3) / rowH);
                int rowsToScroll = std::min(effectiveLines, maxRowsByThird);
                stepUnits = (-static_cast<double>(deltaY) / 120.0) * rowsToScroll;
            }
            if ((stepUnits > 0.0 && m_tableWheelRemainder < 0.0) || (stepUnits < 0.0 && m_tableWheelRemainder > 0.0)) {
                m_tableWheelRemainder = 0.0;
            }
            double total = stepUnits + m_tableWheelRemainder;
            int intDelta = static_cast<int>(std::trunc(total));
            m_tableWheelRemainder = total - intDelta;
            if (intDelta != 0) {
                vBar->setValue(vBar->value() + intDelta);
            }
            we->accept();
            return true;
        }
        if (watched == m_listView->viewport()) {
            bool isHorizontal = (m_currentMode == PreviewViewMode::List);
            QScrollBar* bar = isHorizontal ? m_listView->horizontalScrollBar() : m_listView->verticalScrollBar();
            if (!bar || bar->maximum() <= bar->minimum()) {
                return false;
            }
            double stepPixels = 0.0;
            if (wheelLines < 0) {
                stepPixels = (-static_cast<double>(deltaY) / 120.0) * bar->pageStep();
            } else {
                int effectiveLines = std::max(1, wheelLines);
                QSize grid = m_listView->gridSize();
                int itemStep = isHorizontal ? std::max(1, grid.width()) : std::max(1, grid.height());
                int vpSize = isHorizontal ? m_listView->viewport()->width() : m_listView->viewport()->height();
                int maxUnitsByThird = std::max(1, (vpSize / 3) / itemStep);
                int unitsToScroll = std::min(effectiveLines, maxUnitsByThird);
                stepPixels = (-static_cast<double>(deltaY) / 120.0) * (unitsToScroll * itemStep);
            }
            if ((stepPixels > 0.0 && m_listWheelRemainder < 0.0) || (stepPixels < 0.0 && m_listWheelRemainder > 0.0)) {
                m_listWheelRemainder = 0.0;
            }
            double total = stepPixels + m_listWheelRemainder;
            int intDelta = static_cast<int>(std::round(total));
            m_listWheelRemainder = total - intDelta;
            if (intDelta != 0) {
                bar->setValue(bar->value() + intDelta);
            }
            we->accept();
            return true;
        }
    }
    if (watched == m_tableView->viewport() && event->type() == QEvent::Leave) {
        m_tableView->setProperty("hoveredRow", -1);
        m_tableView->viewport()->update();
    }
    if ((watched == m_tableView || watched == m_listView) && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            QModelIndex idx = currentSelectedIndex();
            if (idx.isValid()) {
                onDoubleClicked(idx);
                return true;
            }
        } else if (ke->key() == Qt::Key_F5) {
            refresh();
            return true;
        } else if (ke->key() == Qt::Key_Space) {
            QApplication::sendEvent(window(), event);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
void WindowGalleryWidget::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    m_viewportDebounceTimer.start(100);
    emit visibilityChanged(true);
}
void WindowGalleryWidget::hideEvent(QHideEvent *event) {
    QWidget::hideEvent(event);
    m_viewportDebounceTimer.stop();
    emit visibilityChanged(false);
}
void WindowGalleryWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    m_viewportDebounceTimer.start(100);
}
void WindowGalleryWidget::finalizeViewModeSwitch(const GalleryAnchorInfo& anchor) {
    QAbstractItemView* targetView = getActiveItemView();
    if (!targetView || !m_model || m_model->itemCount() == 0) {
        m_isViewModeTransitioning = false;
        return;
    }
    QModelIndex targetIndex;
    if (anchor.isValid()) {
        if (anchor.row >= 0 && anchor.row < m_model->itemCount()) {
            if (m_model->galleryItem(anchor.row).absolutePath == anchor.filePath) {
                targetIndex = m_model->index(anchor.row, 0);
            }
        }
        if (!targetIndex.isValid() && !anchor.filePath.isEmpty()) {
            for (int r = 0; r < m_model->itemCount(); ++r) {
                if (m_model->galleryItem(r).absolutePath == anchor.filePath) {
                    targetIndex = m_model->index(r, 0);
                    break;
                }
            }
        }
    }
    if (targetIndex.isValid()) {
        if (anchor.type == GalleryAnchorType::SelectionInView) {
            targetView->scrollTo(targetIndex, QAbstractItemView::PositionAtCenter);
            targetView->setCurrentIndex(targetIndex);
        } else {
            targetView->scrollTo(targetIndex, QAbstractItemView::PositionAtTop);
        }
    }
    m_isViewModeTransitioning = false;
    m_viewportDebounceTimer.start(20);
}