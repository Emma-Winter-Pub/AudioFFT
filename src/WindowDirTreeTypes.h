#pragma once
#include "StorageTypes.h"
#include <QString>
#include <QList>
#include <QMetaType>
enum class DirTreeNodeCategory {
    RootQuickAccess,
    RootThisPC,
    RootNetwork,
    SpecialFolder,
    Drive,
    Directory,
    NetworkShare
};
Q_DECLARE_METATYPE(DirTreeNodeCategory)
enum class DirTreeSpecialFolderType {
    None,
    Desktop,
    Downloads,
    Documents,
    Pictures,
    Music,
    Videos,
    CustomPinned
};
Q_DECLARE_METATYPE(DirTreeSpecialFolderType)
struct DirTreeNodeData {
    QString displayName;
    QString fullPath;
    DirTreeNodeCategory category = DirTreeNodeCategory::Directory;
    DirTreeSpecialFolderType specialType = DirTreeSpecialFolderType::None;
    VolumeTopology volumeTopology;
    bool isVirtual = false;
    bool hasSubdirs = false;
    bool isPopulated = false;
};
Q_DECLARE_METATYPE(DirTreeNodeData)
struct DirTreeRootTopology {
    QList<DirTreeNodeData> quickAccessItems;
    QList<DirTreeNodeData> specialFolders;
    QList<DirTreeNodeData> drives;
    QList<DirTreeNodeData> networkShares;
};
Q_DECLARE_METATYPE(DirTreeRootTopology)