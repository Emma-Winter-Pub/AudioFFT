#include "WindowDirTreeWindowsBackend.h"
#include "StorageWindowsNetworkHelper.h"
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#endif
namespace {
    QString normalizePath(const QString& raw) {
        if (raw.isEmpty()) return QString();
        QString p = QDir::cleanPath(raw);
        p.replace('\\', '/');
        return p;
    }
}
QString WindowDirTreeWindowsBackend::getKnownFolderPath(const GUID& rfid) const {
#ifdef _WIN32
    PWSTR path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(rfid, KF_FLAG_DEFAULT, NULL, &path)) && path) {
        QString result = QString::fromWCharArray(path);
        CoTaskMemFree(path);
        return normalizePath(result);
    }
#endif
    return QString();
}
void WindowDirTreeWindowsBackend::populateQuickAccess(DirTreeRootTopology& topology) {
    struct KnownItem {
        const GUID* guid;
        QString defaultName;
        DirTreeSpecialFolderType type;
    };
    const KnownItem items[] = {
        { &FOLDERID_Desktop,   QObject::tr("桌面"), DirTreeSpecialFolderType::Desktop },
        { &FOLDERID_Downloads, QObject::tr("下载"), DirTreeSpecialFolderType::Downloads },
        { &FOLDERID_Documents, QObject::tr("文档"), DirTreeSpecialFolderType::Documents },
        { &FOLDERID_Pictures,  QObject::tr("图片"), DirTreeSpecialFolderType::Pictures },
        { &FOLDERID_Music,     QObject::tr("音乐"), DirTreeSpecialFolderType::Music },
        { &FOLDERID_Videos,    QObject::tr("视频"), DirTreeSpecialFolderType::Videos }
    };
    for (const auto& item : items) {
        QString path = getKnownFolderPath(*item.guid);
        if (!path.isEmpty() && QDir(path).exists()) {
            DirTreeNodeData node;
            node.displayName = item.defaultName;
            node.fullPath = path;
            node.category = DirTreeNodeCategory::SpecialFolder;
            node.specialType = item.type;
            node.hasSubdirs = true;
            node.hasSubdirs = hasSubdirectories(path);
            topology.quickAccessItems.append(node);
        }
    }
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders", QSettings::NativeFormat);
    QStringList customKeys = reg.childKeys();
    for (const QString& key : customKeys) {
        if (key.startsWith('{') && key.endsWith('}')) {
            QString rawVal = reg.value(key).toString();
            if (!rawVal.isEmpty()) {
                QString expanded = normalizePath(QDir::cleanPath(rawVal));
                if (QDir(expanded).exists()) {
                    bool alreadyExists = false;
                    for (const auto& existing : topology.quickAccessItems) {
                        if (existing.fullPath.compare(expanded, Qt::CaseInsensitive) == 0) {
                            alreadyExists = true;
                            break;
                        }
                    }
                    if (!alreadyExists) {
                        DirTreeNodeData node;
                        node.displayName = QFileInfo(expanded).fileName();
                        node.fullPath = expanded;
                        node.category = DirTreeNodeCategory::SpecialFolder;
                        node.specialType = DirTreeSpecialFolderType::CustomPinned;
                        node.hasSubdirs = true;
                        node.hasSubdirs = hasSubdirectories(expanded);
                        topology.quickAccessItems.append(node);
                    }
                }
            }
        }
    }
}
void WindowDirTreeWindowsBackend::populateSpecialFolders(DirTreeRootTopology& topology) {
    struct FolderDef {
        const GUID* guid;
        QString name;
        DirTreeSpecialFolderType type;
    };
    const FolderDef defs[] = {
        { &FOLDERID_Desktop,   QObject::tr("桌面"), DirTreeSpecialFolderType::Desktop },
        { &FOLDERID_Music,     QObject::tr("音乐"), DirTreeSpecialFolderType::Music },
        { &FOLDERID_Documents, QObject::tr("文档"), DirTreeSpecialFolderType::Documents },
        { &FOLDERID_Downloads, QObject::tr("下载"), DirTreeSpecialFolderType::Downloads },
        { &FOLDERID_Pictures,  QObject::tr("图片"), DirTreeSpecialFolderType::Pictures },
        { &FOLDERID_Videos,    QObject::tr("视频"), DirTreeSpecialFolderType::Videos }
    };
    for (const auto& def : defs) {
        QString p = getKnownFolderPath(*def.guid);
        if (!p.isEmpty() && QDir(p).exists()) {
            DirTreeNodeData node;
            node.displayName = def.name;
            node.fullPath = p;
            node.category = DirTreeNodeCategory::SpecialFolder;
            node.specialType = def.type;
            node.hasSubdirs = true;
            node.hasSubdirs = hasSubdirectories(p);
            topology.specialFolders.append(node);
        }
    }
}
void WindowDirTreeWindowsBackend::populateDrivesAndNetwork(DirTreeRootTopology& topology) {
#ifdef _WIN32
    DWORD oldErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    DWORD len = GetLogicalDriveStringsW(0, nullptr);
    if (len == 0) {
        SetErrorMode(oldErrorMode);
        return;
    }
    std::vector<wchar_t> buffer(len + 1, 0);
    GetLogicalDriveStringsW(len, buffer.data());
    const wchar_t* drivePtr = buffer.data();
    while (*drivePtr) {
        std::wstring wDrive = drivePtr;
        QString drivePath = normalizePath(QString::fromWCharArray(wDrive.c_str()));
        QString driveLetter = drivePath.left(2).toUpper();
        UINT driveType = GetDriveTypeW(wDrive.c_str());
        if (driveType == DRIVE_REMOTE) {
            VolumeTopology netTopo;
            netTopo.originalFilePath = driveLetter;
            StorageWindowsNetworkHelper::resolveNetworkStorage(netTopo);
            DirTreeNodeData node;
            QString shareName = netTopo.networkInfo.share;
            QString server = netTopo.networkInfo.server;
            if (!shareName.isEmpty() && !server.isEmpty()) {
                node.displayName = QString("%1 (\\\\%2) (%3)").arg(shareName, server, driveLetter);
            } else if (!netTopo.networkInfo.uncPath.isEmpty()) {
                node.displayName = QString("%1 (%2)").arg(netTopo.networkInfo.uncPath, driveLetter);
            } else {
                node.displayName = QString(QObject::tr("网络驱动器 (%1)")).arg(driveLetter);
            }
            node.fullPath = drivePath;
            node.category = DirTreeNodeCategory::NetworkShare;
            node.volumeTopology = netTopo;
            node.hasSubdirs = true;
            node.hasSubdirs = hasSubdirectories(drivePath);
            topology.networkShares.append(node);
        }
        else {
            wchar_t volNameBuf[MAX_PATH + 1] = { 0 };
            GetVolumeInformationW(wDrive.c_str(), volNameBuf, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0);
            QString volName = QString::fromWCharArray(volNameBuf).trimmed();
            QString finalLabel;
            if (!volName.isEmpty()) {
                finalLabel = QString("%1 (%2)").arg(volName, driveLetter);
            } else {
                switch (driveType) {
                    case DRIVE_FIXED:     finalLabel = QString(QObject::tr("本地磁盘 (%1)")).arg(driveLetter); break;
                    case DRIVE_REMOVABLE: finalLabel = QString(QObject::tr("可移动磁盘 (%1)")).arg(driveLetter); break;
                    case DRIVE_CDROM:     finalLabel = QString(QObject::tr("CD 驱动器 (%1)")).arg(driveLetter); break;
                    case DRIVE_RAMDISK:   finalLabel = QString(QObject::tr("RAM 磁盘 (%1)")).arg(driveLetter); break;
                    default:              finalLabel = QString(QObject::tr("磁盘 (%1)")).arg(driveLetter); break;
                }
            }
            DirTreeNodeData node;
            node.displayName = finalLabel;
            node.fullPath = drivePath;
            node.category = DirTreeNodeCategory::Drive;
            node.hasSubdirs = (driveType != DRIVE_CDROM);
            node.hasSubdirs = (driveType != DRIVE_CDROM) ? hasSubdirectories(drivePath) : false;
            topology.drives.append(node);
        }
        drivePtr += wcslen(drivePtr) + 1;
    }
    SetErrorMode(oldErrorMode);
#endif
}
DirTreeRootTopology WindowDirTreeWindowsBackend::queryRootTopology() {
    DirTreeRootTopology topology;
    populateQuickAccess(topology);
    populateSpecialFolders(topology);
    populateDrivesAndNetwork(topology);
    return topology;
}
QList<DirTreeNodeData> WindowDirTreeWindowsBackend::querySubdirectories(const QString& dirPath) {
    QList<DirTreeNodeData> result;
    if (dirPath.isEmpty()) return result;
    QDir dir(dirPath);
    if (!dir.exists()) return result;
    QFileInfoList entries = dir.entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
        QDir::Name | QDir::IgnoreCase | QDir::LocaleAware
    );
    result.reserve(entries.size());
    for (const QFileInfo& fi : entries) {
        QString name = fi.fileName();
        if (name.startsWith('$') || name.compare("System Volume Information", Qt::CaseInsensitive) == 0) {
            continue;
        }
        QString cleanSubPath = normalizePath(fi.absoluteFilePath());
        DirTreeNodeData node;
        node.displayName = name;
        node.fullPath = cleanSubPath;
        node.category = DirTreeNodeCategory::Directory;
        node.hasSubdirs = hasSubdirectories(cleanSubPath);
        node.isPopulated = false;
        result.append(node);
    }
    return result;
}
bool WindowDirTreeWindowsBackend::hasSubdirectories(const QString& dirPath) {
    if (dirPath.isEmpty()) return false;
#ifdef _WIN32
    QString searchPath = QDir::toNativeSeparators(dirPath);
    if (!searchPath.endsWith('\\')) searchPath += '\\';
    searchPath += '*';
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(searchPath.toStdWString().c_str(), &findData);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (wcscmp(findData.cFileName, L".") != 0 && wcscmp(findData.cFileName, L"..") != 0) {
                    if (findData.cFileName[0] != L'$' &&
                        _wcsicmp(findData.cFileName, L"System Volume Information") != 0)
                    {
                        FindClose(hFind);
                        return true;
                    }
                }
            }
        } while (FindNextFileW(hFind, &findData));
        FindClose(hFind);
    }
    return false;
#else
    QDir dir(dirPath);
    QStringList subDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    return !subDirs.isEmpty();
#endif
}