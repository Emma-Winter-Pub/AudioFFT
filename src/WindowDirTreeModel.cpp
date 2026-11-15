#include "WindowDirTreeModel.h"
#include "WindowDirTreeUtils.h"
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QApplication>
#include <QStyle>
DirTreeItem::DirTreeItem(const DirTreeNodeData& nodeData, DirTreeItem* parent)
    : data(nodeData), m_parent(parent)
{
}
DirTreeItem::~DirTreeItem() {
    removeChildren();
}
void DirTreeItem::appendChild(DirTreeItem* child) {
    if (child) {
        child->m_parent = this;
        m_children.append(child);
    }
}
void DirTreeItem::removeChildren() {
    qDeleteAll(m_children);
    m_children.clear();
}
DirTreeItem* DirTreeItem::child(int row) {
    if (row >= 0 && row < m_children.size()) {
        return m_children.at(row);
    }
    return nullptr;
}
int DirTreeItem::childCount() const {
    return m_children.size();
}
int DirTreeItem::row() const {
    if (m_parent) {
        return m_parent->m_children.indexOf(const_cast<DirTreeItem*>(this));
    }
    return 0;
}
DirTreeItem* DirTreeItem::parentItem() {
    return m_parent;
}
WindowDirTreeModel::WindowDirTreeModel(QObject *parent)
    : QAbstractItemModel(parent)
    , m_backend(WindowDirTreeUtils::createBackend())
{
    DirTreeNodeData rootData;
    rootData.displayName = "ROOT";
    rootData.isVirtual = true;
    rootData.isPopulated = true;
    m_rootItem = new DirTreeItem(rootData, nullptr);
    rebuildTree();
}
WindowDirTreeModel::~WindowDirTreeModel() {
    delete m_rootItem;
}
void WindowDirTreeModel::rebuildTree() {
    beginResetModel();
    m_rootItem->removeChildren();
    if (!m_backend) {
        endResetModel();
        return;
    }
    DirTreeRootTopology topology = m_backend->queryRootTopology();
    DirTreeNodeData qaRoot;
    qaRoot.displayName = tr("快速访问");
    qaRoot.category = DirTreeNodeCategory::RootQuickAccess;
    qaRoot.isVirtual = true;
    qaRoot.isPopulated = true;
    qaRoot.hasSubdirs = !topology.quickAccessItems.isEmpty();
    auto* qaItem = new DirTreeItem(qaRoot, m_rootItem);
    for (const auto& itemData : topology.quickAccessItems) {
        qaItem->appendChild(new DirTreeItem(itemData, qaItem));
    }
    m_rootItem->appendChild(qaItem);
    DirTreeNodeData pcRoot;
    pcRoot.displayName = tr("此电脑");
    pcRoot.category = DirTreeNodeCategory::RootThisPC;
    pcRoot.isVirtual = true;
    pcRoot.isPopulated = true;
    pcRoot.hasSubdirs = (!topology.specialFolders.isEmpty() || !topology.drives.isEmpty());
    auto* pcItem = new DirTreeItem(pcRoot, m_rootItem);
    for (const auto& sfData : topology.specialFolders) {
        pcItem->appendChild(new DirTreeItem(sfData, pcItem));
    }
    for (const auto& driveData : topology.drives) {
        pcItem->appendChild(new DirTreeItem(driveData, pcItem));
    }
    m_rootItem->appendChild(pcItem);
    DirTreeNodeData netRoot;
    netRoot.displayName = tr("网络");
    netRoot.category = DirTreeNodeCategory::RootNetwork;
    netRoot.isVirtual = true;
    netRoot.isPopulated = true;
    netRoot.hasSubdirs = !topology.networkShares.isEmpty();
    auto* netItem = new DirTreeItem(netRoot, m_rootItem);
    for (const auto& netData : topology.networkShares) {
        netItem->appendChild(new DirTreeItem(netData, netItem));
    }
    m_rootItem->appendChild(netItem);
    endResetModel();
}
DirTreeItem* WindowDirTreeModel::itemFromIndex(const QModelIndex &index) const {
    if (index.isValid()) {
        auto* item = static_cast<DirTreeItem*>(index.internalPointer());
        if (item) return item;
    }
    return m_rootItem;
}
QModelIndex WindowDirTreeModel::index(int row, int column, const QModelIndex &parent) const {
    if (!hasIndex(row, column, parent)) {
        return QModelIndex();
    }
    DirTreeItem* parentItem = itemFromIndex(parent);
    DirTreeItem* childItem = parentItem->child(row);
    if (childItem) {
        return createIndex(row, column, childItem);
    }
    return QModelIndex();
}
QModelIndex WindowDirTreeModel::parent(const QModelIndex &child) const {
    if (!child.isValid()) {
        return QModelIndex();
    }
    DirTreeItem* childItem = itemFromIndex(child);
    DirTreeItem* parentItem = childItem->parentItem();
    if (parentItem == m_rootItem || !parentItem) {
        return QModelIndex();
    }
    return createIndex(parentItem->row(), 0, parentItem);
}
int WindowDirTreeModel::rowCount(const QModelIndex &parent) const {
    DirTreeItem* parentItem = itemFromIndex(parent);
    return parentItem ? parentItem->childCount() : 0;
}
int WindowDirTreeModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return 1;
}
QVariant WindowDirTreeModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid()) return QVariant();
    DirTreeItem* item = itemFromIndex(index);
    if (!item) return QVariant();
    switch (role) {
        case Qt::DisplayRole:
            return item->data.displayName;
        case Qt::ToolTipRole:
        case Qt::UserRole:
            return item->data.fullPath;
        case Qt::UserRole + 1:
            return QVariant::fromValue(item->data.category);
        case Qt::UserRole + 2:
            return QVariant::fromValue(item->data.specialType);
        case Qt::UserRole + 3:
            return QVariant::fromValue(item->data.volumeTopology);
        case Qt::DecorationRole:
            return getNodeIcon(item->data);
        default:
            break;
    }
    return QVariant();
}
Qt::ItemFlags WindowDirTreeModel::flags(const QModelIndex &index) const {
    if (!index.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}
QIcon WindowDirTreeModel::getNodeIcon(const DirTreeNodeData &node) const {
    if (node.category == DirTreeNodeCategory::RootQuickAccess) {
        return QApplication::style()->standardIcon(QStyle::SP_DirHomeIcon);
    }
    if (node.category == DirTreeNodeCategory::RootThisPC) {
        return QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
    }
    if (node.category == DirTreeNodeCategory::RootNetwork) {
        return QApplication::style()->standardIcon(QStyle::SP_DriveNetIcon);
    }
    if (!node.fullPath.isEmpty()) {
        QFileInfo fi(node.fullPath);
        if (fi.isRoot()) {
            return m_iconProvider.icon(QFileIconProvider::Drive);
        }
        return m_iconProvider.icon(fi);
    }
    return QApplication::style()->standardIcon(QStyle::SP_DirIcon);
}
bool WindowDirTreeModel::hasChildren(const QModelIndex &parent) const {
    if (!parent.isValid()) {
        return m_rootItem->childCount() > 0;
    }
    DirTreeItem* item = itemFromIndex(parent);
    if (!item) return false;
    if (item->data.isPopulated) {
        return item->childCount() > 0;
    }
    return item->data.hasSubdirs;
}
bool WindowDirTreeModel::canFetchMore(const QModelIndex &parent) const {
    if (!parent.isValid()) return false;
    DirTreeItem* item = itemFromIndex(parent);
    if (!item) return false;
    return (!item->data.isPopulated && !item->data.fullPath.isEmpty() && m_backend != nullptr);
}
void WindowDirTreeModel::fetchMore(const QModelIndex &parent) {
    if (!parent.isValid() || !m_backend) return;
    DirTreeItem* parentItem = itemFromIndex(parent);
    if (!parentItem || parentItem->data.isPopulated) return;
    QList<DirTreeNodeData> subdirs = m_backend->querySubdirectories(parentItem->data.fullPath);
    if (!subdirs.isEmpty()) {
        beginInsertRows(parent, 0, subdirs.size() - 1);
        for (const auto& subData : subdirs) {
            parentItem->appendChild(new DirTreeItem(subData, parentItem));
        }
        endInsertRows();
    }
    parentItem->data.isPopulated = true;
    parentItem->data.hasSubdirs = !subdirs.isEmpty();
}
void WindowDirTreeModel::populateChildren(DirTreeItem *parentItem) {
    if (!parentItem || parentItem->data.isPopulated || parentItem->data.fullPath.isEmpty() || !m_backend) {
        return;
    }
    QList<DirTreeNodeData> subdirs = m_backend->querySubdirectories(parentItem->data.fullPath);
    for (const auto& subData : subdirs) {
        parentItem->appendChild(new DirTreeItem(subData, parentItem));
    }
    parentItem->data.isPopulated = true;
    parentItem->data.hasSubdirs = !subdirs.isEmpty();
}
QModelIndex WindowDirTreeModel::indexFromPath(const QString &rawPath) {
    if (rawPath.isEmpty()) return QModelIndex();
    QString cleanTarget = QDir::cleanPath(rawPath);
    cleanTarget.replace('\\', '/');
    for (int r = 0; r < m_rootItem->childCount(); ++r) {
        DirTreeItem* categoryItem = m_rootItem->child(r);
        for (int c = 0; c < categoryItem->childCount(); ++c) {
            DirTreeItem* childItem = categoryItem->child(c);
            if (childItem->data.fullPath.compare(cleanTarget, Qt::CaseInsensitive) == 0) {
                return index(c, 0, index(r, 0, QModelIndex()));
            }
        }
    }
    DirTreeItem* thisPCItem = nullptr;
    int thisPCRow = -1;
    for (int r = 0; r < m_rootItem->childCount(); ++r) {
        if (m_rootItem->child(r)->data.category == DirTreeNodeCategory::RootThisPC) {
            thisPCItem = m_rootItem->child(r);
            thisPCRow = r;
            break;
        }
    }
    if (!thisPCItem) return QModelIndex();
    DirTreeItem* currentItem = nullptr;
    int currentItemRow = -1;
    QModelIndex currentIndex = index(thisPCRow, 0, QModelIndex());
    for (int d = 0; d < thisPCItem->childCount(); ++d) {
        DirTreeItem* driveCandidate = thisPCItem->child(d);
        if (driveCandidate->data.category == DirTreeNodeCategory::Drive && !driveCandidate->data.fullPath.isEmpty()) {
            if (cleanTarget.startsWith(driveCandidate->data.fullPath, Qt::CaseInsensitive)) {
                currentItem = driveCandidate;
                currentItemRow = d;
                currentIndex = index(d, 0, currentIndex);
                break;
            }
        }
    }
    if (!currentItem) return QModelIndex();
    if (currentItem->data.fullPath.compare(cleanTarget, Qt::CaseInsensitive) == 0) {
        return currentIndex;
    }
    QString remaining = cleanTarget.mid(currentItem->data.fullPath.length());
    if (remaining.startsWith('/')) remaining = remaining.mid(1);
    QStringList parts = remaining.split('/', Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        if (!currentItem->data.isPopulated) {
            fetchMore(currentIndex);
        }
        bool foundNext = false;
        for (int row = 0; row < currentItem->childCount(); ++row) {
            DirTreeItem* subItem = currentItem->child(row);
            if (subItem->data.displayName.compare(part, Qt::CaseInsensitive) == 0) {
                currentItem = subItem;
                currentItemRow = row;
                currentIndex = index(row, 0, currentIndex);
                foundNext = true;
                break;
            }
        }
        if (!foundNext) {
            return currentIndex;
        }
    }
    return currentIndex;
}
QString WindowDirTreeModel::pathFromIndex(const QModelIndex &index) const {
    if (!index.isValid()) return QString();
    DirTreeItem* item = itemFromIndex(index);
    return item ? item->data.fullPath : QString();
}
DirTreeNodeData WindowDirTreeModel::nodeDataFromIndex(const QModelIndex &index) const {
    if (!index.isValid()) return DirTreeNodeData();
    DirTreeItem* item = itemFromIndex(index);
    return item ? item->data : DirTreeNodeData();
}
void WindowDirTreeModel::refreshNode(const QModelIndex &index) {
    if (!index.isValid()) {
        rebuildTree();
        return;
    }
    DirTreeItem* item = itemFromIndex(index);
    if (!item || item->data.fullPath.isEmpty() || !m_backend) return;
    if (item->childCount() > 0) {
        beginRemoveRows(index, 0, item->childCount() - 1);
        item->removeChildren();
        endRemoveRows();
    }
    item->data.isPopulated = false;
    fetchMore(index);
}