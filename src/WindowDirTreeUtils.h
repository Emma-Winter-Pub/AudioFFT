#pragma once
#include "XDirTreePlatformBackend.h"
#include <memory>
class WindowDirTreeUtils {
public:
    static std::unique_ptr<XDirTreePlatformBackend> createBackend();
};