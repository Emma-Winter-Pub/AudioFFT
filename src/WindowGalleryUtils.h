#pragma once
#include "XGalleryPlatformBackend.h"
#include <memory>
class WindowGalleryUtils {
public:
    static std::unique_ptr<XGalleryPlatformBackend> createBackend();
};