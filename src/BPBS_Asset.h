#pragma once
#include "BPBS_Types.h"
#include <QString>
#include <QImage>
#include <QList>
#include <cstdint>
#include <memory>
struct BPBS_Asset {
    QString filePath;
    QString domainId;
    qint64 fileSize = 0;
    qint64 totalAudioBytes = 0;
    int64_t totalSamples = 0;
    uint64_t fingerprint = 0;
    int trackIndex = -1;
    int channelIndex = -1;
    int lastKnownRank = -1;
    BPBS_CalcParams calcParams;
    BPBS_AudioMetadata metadata;
    QImage l0_image;
    QImage l1_icon;
    QImage l2_icon;
    QImage l3_icon;
    QImage l4_icon;
    QImage l5_icon;
    [[nodiscard]] bool hasL0() const noexcept { return !l0_image.isNull(); }
    void dropL0() noexcept { l0_image = QImage(); }
    [[nodiscard]] qint64 estimatedMemoryUsage() const noexcept {
        qint64 totalBytes = sizeof(BPBS_Asset);
        if (!l0_image.isNull()) totalBytes += l0_image.sizeInBytes();
        if (!l1_icon.isNull())  totalBytes += l1_icon.sizeInBytes();
        if (!l2_icon.isNull())  totalBytes += l2_icon.sizeInBytes();
        if (!l3_icon.isNull())  totalBytes += l3_icon.sizeInBytes();
        if (!l4_icon.isNull())  totalBytes += l4_icon.sizeInBytes();
        if (!l5_icon.isNull())  totalBytes += l5_icon.sizeInBytes();
        return totalBytes;
    }
    void updateColorTable(const QList<QRgb>& colors) {
        if (!l0_image.isNull() && l0_image.format() == QImage::Format_Indexed8) l0_image.setColorTable(colors);
        if (!l1_icon.isNull() && l1_icon.format() == QImage::Format_Indexed8) l1_icon.setColorTable(colors);
        if (!l2_icon.isNull() && l2_icon.format() == QImage::Format_Indexed8) l2_icon.setColorTable(colors);
        if (!l3_icon.isNull() && l3_icon.format() == QImage::Format_Indexed8) l3_icon.setColorTable(colors);
        if (!l4_icon.isNull() && l4_icon.format() == QImage::Format_Indexed8) l4_icon.setColorTable(colors);
        if (!l5_icon.isNull() && l5_icon.format() == QImage::Format_Indexed8) l5_icon.setColorTable(colors);
    }
};
using BPBS_AssetPtr = std::shared_ptr<BPBS_Asset>;