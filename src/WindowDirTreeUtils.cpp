#include "WindowDirTreeUtils.h"
#if defined(_WIN32)
    #include "WindowDirTreeWindowsBackend.h"
#endif
std::unique_ptr<XDirTreePlatformBackend> WindowDirTreeUtils::createBackend() {
#if defined(_WIN32)
    return std::make_unique<WindowDirTreeWindowsBackend>();
#else
    return nullptr;
#endif
}