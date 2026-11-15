#include "WindowGalleryUtils.h"
#if defined(_WIN32)
    #include "WindowGalleryWindowsBackend.h"
#endif
std::unique_ptr<XGalleryPlatformBackend> WindowGalleryUtils::createBackend() {
#if defined(_WIN32)
    return std::make_unique<WindowGalleryWindowsBackend>();
#else
    return nullptr;
#endif
}