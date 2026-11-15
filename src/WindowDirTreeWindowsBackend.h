#pragma once
#include "XDirTreePlatformBackend.h"
class WindowDirTreeWindowsBackend : public XDirTreePlatformBackend {
public:
    WindowDirTreeWindowsBackend() = default;
    ~WindowDirTreeWindowsBackend() override = default;
    DirTreeRootTopology queryRootTopology() override;
    QList<DirTreeNodeData> querySubdirectories(const QString& dirPath) override;
    bool hasSubdirectories(const QString& dirPath) override;
private:
    QString getKnownFolderPath(const struct _GUID& rfid) const;
    void populateQuickAccess(DirTreeRootTopology& topology);
    void populateSpecialFolders(DirTreeRootTopology& topology);
    void populateDrivesAndNetwork(DirTreeRootTopology& topology);
};