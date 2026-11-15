#pragma once
#include "XGalleryPlatformBackend.h"
#include <QHash>
#include <mutex>
#include <string>
class WindowGalleryWindowsBackend : public XGalleryPlatformBackend {
public:
    WindowGalleryWindowsBackend() = default;
    ~WindowGalleryWindowsBackend() override = default;
    QIcon queryFileIcon(const QString& filePath, bool isDirectory) override;
    QString queryFileTypeDescription(const QString& filePath, bool isDirectory) override;
private:
    QIcon extractMultiResolutionIcon(const std::wstring& pathOrDummy, unsigned long fileAttributes);
    mutable std::mutex           m_mutex;
    QHash<QString, QIcon>        m_iconCache;
    QHash<QString, QString>      m_typeDescriptionCache;
    QIcon                        m_folderIcon;
};