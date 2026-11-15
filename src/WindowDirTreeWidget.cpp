#include "WindowDirTreeWidget.h"
#include "WindowDirTreeModel.h"
#include <QVBoxLayout>
#include <QTreeView>
#include <QStyleFactory>
#include <QHeaderView>
#include <QMenu>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QKeyEvent>
WindowDirTreeWidget::WindowDirTreeWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    setupModel();
}
void WindowDirTreeWidget::setupUi() {
    setAttribute(Qt::WA_StyledBackground, true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_treeView = new QTreeView(this);
    QStyle* winStyle = QStyleFactory::create("windows");
    if (winStyle) {
        m_treeView->setStyle(winStyle);
    }
    m_treeView->setStyleSheet(R"(
        QTreeView {
            background-color: rgb(78, 90, 110);
            color: rgb(217, 217, 217);
            font-size: 9pt;
            border: none;
            outline: none;
        }
        QTreeView::item {
            height: 20px;
        }
        QTreeView::item:hover {
            background-color: rgb(55, 65, 81);
        }
        QTreeView::item:selected {
            background-color: #4A90E2;
            color: white;
        }
    )");
    m_treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_treeView->setDragEnabled(false);
    m_treeView->setHeaderHidden(true);
    m_treeView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_treeView->installEventFilter(this);
    layout->addWidget(m_treeView);
    connect(m_treeView, &QTreeView::clicked, this, &WindowDirTreeWidget::onItemClicked);
    connect(m_treeView, &QTreeView::customContextMenuRequested, this, &WindowDirTreeWidget::showContextMenu);
}
void WindowDirTreeWidget::setupModel() {
    m_treeModel = new WindowDirTreeModel(this);
    m_treeView->setModel(m_treeModel);
    for (int r = 0; r < m_treeModel->rowCount(); ++r) {
        QModelIndex rootCategoryIdx = m_treeModel->index(r, 0);
        auto category = rootCategoryIdx.data(Qt::UserRole + 1).value<DirTreeNodeCategory>();
        if (category == DirTreeNodeCategory::RootQuickAccess || category == DirTreeNodeCategory::RootThisPC) {
            m_treeView->expand(rootCategoryIdx);
        }
    }
}
QString WindowDirTreeWidget::currentSelectedPath() const {
    QModelIndex currentIndex = m_treeView->currentIndex();
    if (currentIndex.isValid()) {
        return m_treeModel->pathFromIndex(currentIndex);
    }
    return QString();
}
void WindowDirTreeWidget::onItemClicked(const QModelIndex &index) {
    if (!index.isValid() || m_blockSelectionSignal) return;
    QString path = m_treeModel->pathFromIndex(index);
    if (!path.isEmpty() && QDir(path).exists()) {
        emit directorySelected(path);
    }
}
void WindowDirTreeWidget::setCurrentDirectory(const QString& rawPath) {
    if (rawPath.isEmpty() || !m_treeModel) return;
    QString cleanPath = QDir::cleanPath(rawPath);
    cleanPath.replace('\\', '/');
    QModelIndex curIdx = m_treeView->currentIndex();
    if (curIdx.isValid() && m_treeModel->pathFromIndex(curIdx).compare(cleanPath, Qt::CaseInsensitive) == 0) {
        return;
    }
    QModelIndex targetIndex = m_treeModel->indexFromPath(cleanPath);
    if (!targetIndex.isValid()) return;
    QModelIndex parentIdx = targetIndex.parent();
    while (parentIdx.isValid()) {
        m_treeView->expand(parentIdx);
        parentIdx = parentIdx.parent();
    }
    m_blockSelectionSignal = true;
    m_treeView->setCurrentIndex(targetIndex);
    m_treeView->scrollTo(targetIndex, QAbstractItemView::PositionAtCenter);
    m_blockSelectionSignal = false;
}
void WindowDirTreeWidget::refresh() {
    if (m_treeModel) {
        QString prevPath = currentSelectedPath();
        m_treeModel->rebuildTree();
        if (!prevPath.isEmpty()) {
            setCurrentDirectory(prevPath);
        }
    }
}
void WindowDirTreeWidget::showContextMenu(const QPoint &pos) {
    QModelIndex index = m_treeView->indexAt(pos);
    if (!index.isValid()) return;
    QString path = m_treeModel->pathFromIndex(index);
    bool isDirNode = (!path.isEmpty() && QDir(path).exists());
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
    QAction* actExpandCollapse = nullptr;
    if (m_treeModel->hasChildren(index)) {
        bool isExpanded = m_treeView->isExpanded(index);
        actExpandCollapse = menu.addAction(isExpanded ? tr("折叠") : tr("展开"));
    }
    QAction* actOpenExplorer = nullptr;
    QAction* actCopyPath = nullptr;
    QAction* actExportFolder = nullptr;
    if (isDirNode) {
        menu.addSeparator();
        actOpenExplorer = menu.addAction(tr("在文件资源管理器中打开"));
        actCopyPath     = menu.addAction(tr("复制路径"));
        menu.addSeparator();
        actExportFolder = menu.addAction(tr("导出此文件夹的所有频谱图"));
    }
    menu.addSeparator();
    QAction* actRefresh = menu.addAction(tr("刷新"));
    QAction* selectedAction = menu.exec(m_treeView->viewport()->mapToGlobal(pos));
    if (!selectedAction) return;
    if (selectedAction == actExpandCollapse) {
        m_treeView->setExpanded(index, !m_treeView->isExpanded(index));
    } else if (selectedAction == actOpenExplorer) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir::toNativeSeparators(path)));
    } else if (selectedAction == actCopyPath) {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(path));
    } else if (selectedAction == actExportFolder) {
        emit exportFolderRequested(path);
    } else if (selectedAction == actRefresh) {
        m_treeModel->refreshNode(index);
    }
}
bool WindowDirTreeWidget::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_treeView && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        QModelIndex currentIdx = m_treeView->currentIndex();
        if (currentIdx.isValid()) {
            if (keyEvent->key() == Qt::Key_Right) {
                if (m_treeModel->hasChildren(currentIdx)) {
                    if (!m_treeView->isExpanded(currentIdx)) {
                        m_treeView->expand(currentIdx);
                        return true;
                    } else if (m_treeModel->rowCount(currentIdx) > 0) {
                        m_treeView->setCurrentIndex(m_treeModel->index(0, 0, currentIdx));
                        return true;
                    }
                }
            } else if (keyEvent->key() == Qt::Key_Left) {
                if (m_treeView->isExpanded(currentIdx)) {
                    m_treeView->collapse(currentIdx);
                    return true;
                } else {
                    QModelIndex parentIdx = currentIdx.parent();
                    if (parentIdx.isValid()) {
                        m_treeView->setCurrentIndex(parentIdx);
                        return true;
                    }
                }
            } else if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                onItemClicked(currentIdx);
                return true;
            } else if (keyEvent->key() == Qt::Key_Space) {
                QApplication::sendEvent(window(), event);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}