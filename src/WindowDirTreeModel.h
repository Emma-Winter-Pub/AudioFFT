#pragma once
#include "WindowDirTreeTypes.h"
#include "XDirTreePlatformBackend.h"
#include <QAbstractItemModel>
#include <QFileIconProvider>
#include <memory>
class DirTreeItem {
public:
    explicit DirTreeItem(const DirTreeNodeData& data, DirTreeItem* parent = nullptr);
    ~DirTreeItem();
    void appendChild(DirTreeItem* child);
    void removeChildren();
    DirTreeItem* child(int row);
    int childCount() const;
    int row() const;
    DirTreeItem* parentItem();
    DirTreeNodeData data;
private:
    QList<DirTreeItem*> m_children;
    DirTreeItem*        m_parent = nullptr;
};
class WindowDirTreeModel : public QAbstractItemModel {
    Q_OBJECT
public:
    explicit WindowDirTreeModel(QObject *parent = nullptr);
    ~WindowDirTreeModel() override;
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;
    QModelIndex indexFromPath(const QString &path);
    QString pathFromIndex(const QModelIndex &index) const;
    DirTreeNodeData nodeDataFromIndex(const QModelIndex &index) const;
public slots:
    void rebuildTree();
    void refreshNode(const QModelIndex &index);
private:
    void populateChildren(DirTreeItem *parentItem);
    DirTreeItem* itemFromIndex(const QModelIndex &index) const;
    QIcon getNodeIcon(const DirTreeNodeData &node) const;
    std::unique_ptr<XDirTreePlatformBackend> m_backend;
    DirTreeItem*                             m_rootItem = nullptr;
    mutable QFileIconProvider               m_iconProvider;
};