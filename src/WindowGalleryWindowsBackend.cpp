#include "WindowGalleryWindowsBackend.h"
#include <QFileInfo>
#include <QPixmap>
#include <QImage>
#include <QDir>
#include <algorithm>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commoncontrols.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
namespace {
    QPixmap hIconToPixmap(HICON hIcon, int size) {
        if (!hIcon) return QPixmap();
        HDC screenDC = GetDC(NULL);
        HDC memDC = CreateCompatibleDC(screenDC);
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = size;
        bi.bmiHeader.biHeight = -size;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP hBitmap = CreateDIBSection(screenDC, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        HGDIOBJ oldBitmap = SelectObject(memDC, hBitmap);
        memset(bits, 0, size * size * 4);
        DrawIconEx(memDC, 0, 0, hIcon, size, size, 0, NULL, DI_NORMAL);
        QImage img(static_cast<const uchar*>(bits), size, size, QImage::Format_ARGB32_Premultiplied);
        QPixmap pixmap = QPixmap::fromImage(img.copy());
        SelectObject(memDC, oldBitmap);
        DeleteObject(hBitmap);
        DeleteDC(memDC);
        ReleaseDC(NULL, screenDC);
        return pixmap;
    }
    HICON getIconFromImageList(int iImageList, int iconIndex) {
        typedef HRESULT(WINAPI* PFN_SHGetImageList)(int, REFIID, void**);
        static PFN_SHGetImageList pfnSHGetImageList = nullptr;
        static bool initialized = false;
        if (!initialized) {
            HMODULE hShell32 = GetModuleHandleW(L"shell32.dll");
            if (hShell32) {
                pfnSHGetImageList = reinterpret_cast<PFN_SHGetImageList>(
                    GetProcAddress(hShell32, "SHGetImageList")
                );
            }
            initialized = true;
        }
        if (!pfnSHGetImageList) return nullptr;
        IImageList* pImageList = nullptr;
        HRESULT hr = pfnSHGetImageList(iImageList, IID_IImageList, reinterpret_cast<void**>(&pImageList));
        if (SUCCEEDED(hr) && pImageList) {
            HICON hIcon = nullptr;
            hr = pImageList->GetIcon(iconIndex, ILD_TRANSPARENT, &hIcon);
            pImageList->Release();
            if (SUCCEEDED(hr)) {
                return hIcon;
            }
        }
        return nullptr;
    }
}
#endif
QIcon WindowGalleryWindowsBackend::extractMultiResolutionIcon(const std::wstring& pathOrDummy, unsigned long fileAttributes) {
#ifdef _WIN32
    SHFILEINFOW sfi = {};
    DWORD_PTR res = SHGetFileInfoW(
        pathOrDummy.c_str(),
        fileAttributes,
        &sfi,
        sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES
    );
    if (res == 0) {
        return QIcon();
    }
    int sysIconIndex = sfi.iIcon;
    QIcon multiResIcon;
    HICON hSmall = getIconFromImageList(SHIL_SMALL, sysIconIndex);
    if (hSmall) {
        multiResIcon.addPixmap(hIconToPixmap(hSmall, 16));
        DestroyIcon(hSmall);
    }
    HICON hLarge = getIconFromImageList(SHIL_LARGE, sysIconIndex);
    if (hLarge) {
        multiResIcon.addPixmap(hIconToPixmap(hLarge, 32));
        DestroyIcon(hLarge);
    }
    HICON hExtraLarge = getIconFromImageList(SHIL_EXTRALARGE, sysIconIndex);
    if (hExtraLarge) {
        multiResIcon.addPixmap(hIconToPixmap(hExtraLarge, 48));
        DestroyIcon(hExtraLarge);
    }
    HICON hJumbo = getIconFromImageList(SHIL_JUMBO, sysIconIndex);
    if (hJumbo) {
        multiResIcon.addPixmap(hIconToPixmap(hJumbo, 256));
        DestroyIcon(hJumbo);
    }
    return multiResIcon;
#else
    Q_UNUSED(pathOrDummy);
    Q_UNUSED(fileAttributes);
    return QIcon();
#endif
}
QIcon WindowGalleryWindowsBackend::queryFileIcon(const QString& filePath, bool isDirectory) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (isDirectory) {
        if (!m_folderIcon.isNull()) {
            return m_folderIcon;
        }
#ifdef _WIN32
        m_folderIcon = extractMultiResolutionIcon(L"dummy_folder", FILE_ATTRIBUTE_DIRECTORY);
        return m_folderIcon;
#endif
    }
    QString ext = QFileInfo(filePath).suffix().toLower();
    if (!ext.isEmpty()) {
        auto it = m_iconCache.find(ext);
        if (it != m_iconCache.end()) {
            return it.value();
        }
    }
#ifdef _WIN32
    std::wstring dummyName = L"dummy." + ext.toStdWString();
    QIcon icon = extractMultiResolutionIcon(dummyName, FILE_ATTRIBUTE_NORMAL);
    if (!icon.isNull() && !ext.isEmpty()) {
        m_iconCache[ext] = icon;
    }
    return icon;
#else
    return QIcon();
#endif
}
QString WindowGalleryWindowsBackend::queryFileTypeDescription(const QString& filePath, bool isDirectory) {
    if (isDirectory) {
        return QObject::tr("文件夹");
    }
    QString ext = QFileInfo(filePath).suffix().toLower();
    if (!ext.isEmpty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_typeDescriptionCache.find(ext);
        if (it != m_typeDescriptionCache.end()) {
            return it.value();
        }
    }
    QString description;
#ifdef _WIN32
    std::wstring dummyName = L"dummy." + ext.toStdWString();
    SHFILEINFOW sfi = {};
    DWORD_PTR res = SHGetFileInfoW(
        dummyName.c_str(),
        FILE_ATTRIBUTE_NORMAL,
        &sfi,
        sizeof(sfi),
        SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES
    );
    if (res != 0 && sfi.szTypeName[0] != L'\0') {
        description = QString::fromWCharArray(sfi.szTypeName);
    } else {
        description = ext.toUpper() + QObject::tr(" 文件");
    }
#else
    description = ext.toUpper() + QObject::tr(" 文件");
#endif
    if (!ext.isEmpty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_typeDescriptionCache[ext] = description;
    }
    return description;
}