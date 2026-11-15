#include "BatchPreviewStreamingWidget.h"
#include "BatchPreviewStreamingViewer.h"
#include "BatchPreviewStreamingProcessor.h"
#include "RibbonButton.h"
#include "ImageExportDialog.h"
#include "PlayerFfmpegProvider.h"
#include "ImageEncoderFactory.h"
#include "XImageEncoder.h"
#include "FullLoadPainter.h"
#include "WindowGalleryTypes.h"
#include <QVBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QMenu>
#include <QtConcurrent>
#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>
#include <QSpinBox>
#include <QToolButton>
#include <QDir>
#include <QTimer>
#include <QListWidget>
#include <algorithm>
BatchPreviewStreamingWidget::BatchPreviewStreamingWidget(QWidget *parent)
    : SpectrogramWidgetBase(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "BatchPreviewStreamingWidget { background-color: rgb(78, 90, 110); }"
        "QToolButton { background-color: rgb(78, 90, 110); border: none; border-radius: 2px; color: #D9D9D9; }"
        "QToolButton:hover { background-color: #3B4453; color: #FFFFFF; }"
        "QToolButton:pressed { background-color: #2B333E; }"
        "QToolButton:checked { background-color: #4A90E2; color: #FFFFFF; }"
        "QToolButton::menu-indicator { image: none; }"
    );
    m_processor = new BatchPreviewStreamingProcessor(this);
    connect(m_processor, &BatchPreviewStreamingProcessor::logMessage, this, &BatchPreviewStreamingWidget::logMessageGenerated);
    connect(m_processor, &BatchPreviewStreamingProcessor::processingStarted, this, &BatchPreviewStreamingWidget::onProcessingStarted);
    connect(m_processor, &BatchPreviewStreamingProcessor::chunkReady, this, &BatchPreviewStreamingWidget::onChunkReady);
    connect(m_processor, &BatchPreviewStreamingProcessor::processingFinished, this, &BatchPreviewStreamingWidget::onProcessingFinished);
    connect(m_processor, &BatchPreviewStreamingProcessor::processingFailed, this, &BatchPreviewStreamingWidget::onProcessingFailed);
    setupBaseUI();
    m_viewer = new BatchPreviewStreamingViewer(this);
    m_viewerLayout->addWidget(m_viewer);
    setupConnections();
    m_viewer->setShowGrid(m_btnGrid->isChecked());
    m_viewer->setVerticalZoomEnabled(m_btnZoom->isChecked());
    m_viewer->setComponentsVisible(m_btnComponents->isChecked());
    retranslateBaseUi();
    m_currentFingerprint = generateFingerprint();
}
BatchPreviewStreamingWidget::~BatchPreviewStreamingWidget() {
    stopStream();
}
void BatchPreviewStreamingWidget::setupConnections() {
    connect(m_viewer, &BatchPreviewStreamingViewer::fileDropped, this, [this](const QString& path) {
        handleFileOpen(path);
    });
    connect(m_viewer, &BatchPreviewStreamingViewer::seekRequested, this, &BatchPreviewStreamingWidget::seekRequested);
    connect(this, &SpectrogramWidgetBase::gridVisibilityChanged, m_viewer, &BatchPreviewStreamingViewer::setShowGrid);
    connect(this, &SpectrogramWidgetBase::zoomToggleChanged, m_viewer, &BatchPreviewStreamingViewer::setVerticalZoomEnabled);
    connect(this, &SpectrogramWidgetBase::componentsVisibilityChanged, m_viewer, &BatchPreviewStreamingViewer::setComponentsVisible);
    connect(this, &SpectrogramWidgetBase::curveSettingsChanged, m_viewer, &BatchPreviewStreamingViewer::setCurveType);
    connect(this, &SpectrogramWidgetBase::paletteSettingsChanged, this, [this](const QString& paletteId, bool inverted, bool negative) {
        m_viewer->setPalette(paletteId, inverted, negative);
        if (m_p1Asset) {
            m_p1Asset->updateColorTable(ColorPaletteFactory::instance().getPalette(paletteId, inverted, negative));
            emit p1AssetGenerated(m_p1Asset->filePath);
        }
        if (m_bpbsProcessor) {
            m_bpbsProcessor->updatePalette(paletteId, inverted, negative);
        }
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("配色方案已变更"));
    });
    connect(this, &SpectrogramWidgetBase::palettePreviewRequested, this, [this](const QString& paletteId, bool inverted, bool negative) {
        m_viewer->setPalette(paletteId, inverted, negative);
        if (m_p1Asset) {
            m_p1Asset->updateColorTable(ColorPaletteFactory::instance().getPalette(paletteId, inverted, negative));
            emit p1AssetGenerated(m_p1Asset->filePath);
        }
        if (m_bpbsProcessor) {
            m_bpbsProcessor->updatePalette(paletteId, inverted, negative);
        }
    });
    connect(this, &SpectrogramWidgetBase::dbSettingsChanged, this, [this](double min, double max) {
        m_viewer->setMinDb(min);
        m_viewer->setMaxDb(max);
    });
    connect(this, &SpectrogramWidgetBase::parameterChanged, this, &BatchPreviewStreamingWidget::restartStream);
    connect(this, &SpectrogramWidgetBase::openFileRequested, this, &BatchPreviewStreamingWidget::onOpenFileClicked);
    connect(this, &SpectrogramWidgetBase::saveFileRequested, this, &BatchPreviewStreamingWidget::onSaveClicked);
}
void BatchPreviewStreamingWidget::retranslateBaseUi() {
    SpectrogramWidgetBase::retranslateBaseUi();
    if (m_isCueMode && m_currentCueSheet.has_value()) {
        int displayNum = 1;
        if (m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
            displayNum = m_currentCueSheet->tracks[m_currentCueTrackIndex].number;
        } else if (!m_currentCueSheet->tracks.isEmpty()) {
            displayNum = m_currentCueSheet->tracks.first().number;
        }
        m_btnTrack->setText(QString(tr("分轨:%1")).arg(displayNum, 2, 10, QChar('0')));
    }
    else {
        if (m_currentTrackIdx == -1) {
            m_btnTrack->setText(tr("音轨:自动"));
        }
        else {
            m_btnTrack->setText(QString(tr("音轨:%1")).arg(m_currentTrackIdx));
        }
    }
    if (m_currentChannelIdx == -1) {
        m_btnChannel->setText(tr("声道:合并"));
    }
    else {
        QString chName;
        if (m_currentMetadata.tracks.size() > 0) {
            for (const auto& t : m_currentMetadata.tracks) {
                if (t.index == m_currentMetadata.currentTrackIndex) {
                    if (m_currentChannelIdx < t.channelNames.size())
                        chName = t.channelNames[m_currentChannelIdx];
                    break;
                }
            }
        }
        if (chName.isEmpty()) chName = QString("%1").arg(m_currentChannelIdx + 1);
        m_btnChannel->setText(tr("声道:") + chName);
    }
}
void BatchPreviewStreamingWidget::stopStream() {
    if (m_processor->isRunning()) {
        m_processor->stopProcessing();
        m_processor->wait();
    }
}
void BatchPreviewStreamingWidget::restartStream() {
    m_currentFingerprint = generateFingerprint();
    if (m_bpbsProcessor) {
        m_bpbsProcessor->updatePreviewSettings(getCurrentExportSettings());
    }
    emit logMessageGenerated("-----------------------------------------------------------------------");
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("参数已经变更 更新后台数据"));
    if (!m_isCueMode && m_bpbsCache && !m_currentFilePath.isEmpty()) {
        BPBS_AssetPtr promotedAsset = m_bpbsCache->find(m_currentFilePath, m_currentFingerprint);
        if (promotedAsset && promotedAsset->hasL0()) {
            bool isStandardChannel = (m_currentChannelIdx == -1);
            bool isStandardTrack = (m_currentTrackIdx == -1 || m_currentTrackIdx == promotedAsset->trackIndex);
            if (isStandardChannel && isStandardTrack) {
                emit logMessageGenerated(tr("    读取后台缓存"));
                m_p1Asset = std::make_shared<BPBS_Asset>(*promotedAsset);
                applyAssetToViewer(m_p1Asset);
                return;
            }
        }
    }
    startStream();
}
void BatchPreviewStreamingWidget::startStream() {
    if (m_currentFilePath.isEmpty()) return;
    stopStream();
    if (m_isAutoPrecision) updateAutoPrecision();
    emit playerProviderReady(nullptr, 0.0);
    m_viewer->reset();
    int fftSize = getRequiredFftSize(m_currentHeight);
    double intervalParam = m_isAutoPrecision ? 0.0 : m_currentInterval;
    double startSec = 0.0;
    double endSec = 0.0;
    std::optional<CueSheet> cueSheetToSend = std::nullopt;
    if (m_isCueMode && m_currentCueSheet.has_value()) {
        cueSheetToSend = m_currentCueSheet;
        if (m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
            const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
            startSec = t.getStartSeconds();
            endSec = t.getEndSeconds();
        }
    }
    m_processor->startProcessing(
        m_currentFilePath,
        intervalParam,
        m_currentHeight,
        fftSize,
        m_currentCurveType,
        m_currentMinDb,
        m_currentMaxDb,
        m_currentPaletteId,
        m_paletteInverted,
        m_paletteNegative,
        m_currentWindowType,
        m_currentTrackIdx,
        m_currentChannelIdx,
        startSec,
        endSec,
        cueSheetToSend
    );
}
void BatchPreviewStreamingWidget::onProcessingStarted(const BatchPreviewStreamingTypes::BatchPreviewStreamingAudioMetadata& metadata) {
    m_currentMetadata = metadata;
    if (metadata.preciseDurationMicroseconds > 0) {
        m_preciseDurationStr = BatchPreviewStreamingUtils::formatPreciseDuration(metadata.preciseDurationMicroseconds);
    } else {
        m_preciseDurationStr.clear();
    }
    if (!m_isCueMode) {
        QMenu* trackMenu = m_btnTrack->menu();
        trackMenu->clear();
        QAction* actAuto = trackMenu->addAction(tr("自动选择"));
        connect(actAuto, &QAction::triggered, this, [=]() {
            m_btnTrack->setText(tr("音轨:自动"));
            onTrackActionTriggered(-1);
        });
        for (const auto& trk : metadata.tracks) {
            QAction* act = trackMenu->addAction(trk.name);
            connect(act, &QAction::triggered, this, [=]() {
                m_btnTrack->setText(QString(tr("音轨:%1")).arg(trk.index));
                onTrackActionTriggered(trk.index);
            });
            if (trk.index == metadata.currentTrackIndex) {
                m_btnTrack->setText(QString(tr("音轨:%1")).arg(trk.index));
            }
        }
    }
    QMenu* chMenu = m_btnChannel->menu();
    chMenu->clear();
    QAction* actMix = chMenu->addAction(tr("合并所有声道"));
    connect(actMix, &QAction::triggered, this, [=]() {
        m_btnChannel->setText(tr("声道:合并"));
        onChannelActionTriggered(-1);
    });
    for (const auto& trk : metadata.tracks) {
        if (trk.index == metadata.currentTrackIndex) {
            for (int i=0; i<trk.channels; ++i) {
                QString name = (i < trk.channelNames.size()) ? trk.channelNames[i] : QString::number(i+1);
                QAction* act = chMenu->addAction(name);
                connect(act, &QAction::triggered, this, [=]() {
                    m_btnChannel->setText(tr("声道:") + name);
                    onChannelActionTriggered(i);
                });
            }
            break;
        }
    }
    updateAutoPrecision();
    int fftSize = getRequiredFftSize(m_currentHeight);
    long long totalSamplesApprox = static_cast<long long>(metadata.sampleRate * metadata.durationSec + 0.5);
    if (totalSamplesApprox < fftSize) {
        onProcessingFailed(QString(tr("音频时长过短（总采样%1） 无法进行%2点傅里叶变换")).arg(totalSamplesApprox).arg(fftSize));
        stopStream();
        return;
    }
    double effectiveInterval = (m_currentInterval <= 0.0) ? (static_cast<double>(fftSize) / metadata.sampleRate) : m_currentInterval;
    int hopSize = std::max(1, static_cast<int>(metadata.sampleRate * effectiveInterval + 0.5));
    int estimatedWidth;
    if (m_isAutoPrecision) {
        estimatedWidth = static_cast<int>((totalSamplesApprox / fftSize) + 1);
    } else {
        estimatedWidth = static_cast<int>(((totalSamplesApprox - fftSize) / hopSize) + 1);
    }
    if (estimatedWidth < 1) estimatedWidth = 1;
    m_viewer->initCanvas(estimatedWidth, m_currentHeight);
    m_viewer->setAudioProperties(metadata.durationSec, m_preciseDurationStr, metadata.sampleRate);
}
void BatchPreviewStreamingWidget::onChunkReady(const QImage& chunk, double startTime, double duration) {
    Q_UNUSED(startTime); Q_UNUSED(duration);
    m_viewer->appendChunk(chunk);
}
void BatchPreviewStreamingWidget::onProcessingFinished(double realDuration, qint64 totalAudioBytes, double exactDuration){
    setBaseControlsEnabled(true);
    m_viewer->setFinished();
    m_currentMetadata.durationSec = realDuration;
    m_currentMetadata.preciseDurationMicroseconds = static_cast<long long>(realDuration * 1000000.0);
    if (!m_isCueMode && exactDuration > 1e-9 && totalAudioBytes > 0) {
        m_currentMetadata.bitRate = static_cast<qint64>(std::round((totalAudioBytes * 8.0) / exactDuration));
        m_currentMetadata.bitrate = m_currentMetadata.bitRate;
    }
    m_preciseDurationStr = BatchPreviewStreamingUtils::formatPreciseDuration(m_currentMetadata.preciseDurationMicroseconds);
    m_viewer->setAudioProperties(m_currentMetadata.durationSec, m_preciseDurationStr, m_currentMetadata.sampleRate);
    const QImage& finalImage = m_viewer->getFullSpectrogram();
    if (!finalImage.isNull()) {
        emit logMessageGenerated(QString(tr("        [分辨率] %1×%2")).arg(finalImage.width()).arg(finalImage.height()));
        if (!m_isCueMode) {
            BPBS_AudioMetadata p1Meta;
            p1Meta.filePath = m_currentFilePath;
            p1Meta.fileSizeBytes = QFileInfo(m_currentFilePath).size();
            p1Meta.totalAudioBytes = totalAudioBytes;
            p1Meta.totalSamples = (m_currentMetadata.sampleRate > 0)
                ? static_cast<int64_t>(std::llround(realDuration * m_currentMetadata.sampleRate))
                : 0;
            p1Meta.formatName = m_currentMetadata.formatName;
            p1Meta.formatLongName = m_currentMetadata.formatName;
            p1Meta.codecName = m_currentMetadata.codecName;
            p1Meta.codecLongName = m_currentMetadata.codecName;
            p1Meta.sampleRateHz = m_currentMetadata.sampleRate;
            p1Meta.bitrateBps = m_currentMetadata.bitrate;
            p1Meta.preciseBitrateBps = m_currentMetadata.bitrate;
            p1Meta.sourceBitDepth = m_currentMetadata.sourceBitDepth;
            p1Meta.durationSeconds = m_currentMetadata.durationSec;
            p1Meta.preciseDurationSeconds = m_currentMetadata.durationSec;
            p1Meta.durationMicroseconds = m_currentMetadata.preciseDurationMicroseconds;
            p1Meta.title = m_currentMetadata.title;
            p1Meta.artist = m_currentMetadata.artist;
            p1Meta.album = m_currentMetadata.album;
            p1Meta.defaultTrackIndex = m_currentMetadata.defaultTrackIndex;
            for (const auto& t : m_currentMetadata.tracks) {
                BPBS_TrackInfo ti;
                ti.index = t.index;
                ti.channels = t.channels;
                ti.channelLayout = t.channelLayout;
                ti.channelNames = t.channelNames;
                p1Meta.tracks.append(ti);
            }
            QString domain = QFileInfo(m_currentFilePath).absolutePath().replace('\\', '/');
            m_p1Asset = std::make_shared<BPBS_Asset>();
            m_p1Asset->filePath = m_currentFilePath;
            m_p1Asset->domainId = domain;
            m_p1Asset->fileSize = p1Meta.fileSizeBytes;
            m_p1Asset->totalAudioBytes = p1Meta.totalAudioBytes;
            m_p1Asset->totalSamples = p1Meta.totalSamples;
            m_p1Asset->fingerprint = m_currentFingerprint;
            m_p1Asset->lastKnownRank = -1;
            m_p1Asset->trackIndex = (m_currentTrackIdx == -1) ? m_currentMetadata.defaultTrackIndex : m_currentTrackIdx;
            m_p1Asset->channelIndex = m_currentChannelIdx;
            m_p1Asset->calcParams = currentCalcParams();
            m_p1Asset->metadata = p1Meta;
            m_p1Asset->l0_image = finalImage;
            m_p1Asset->l1_icon = downsampleIndexed8(finalImage, 256, 256);
            m_p1Asset->l2_icon = downsampleIndexed8(finalImage, 96, 96);
            m_p1Asset->l3_icon = downsampleIndexed8(finalImage, 48, 48);
            m_p1Asset->l4_icon = downsampleIndexed8(finalImage, 32, 32);
            m_p1Asset->l5_icon = downsampleIndexed8(finalImage, 16, 16);
            emit p1AssetGenerated(m_currentFilePath);
            if (m_bpbsProcessor) {
                m_bpbsProcessor->updateForegroundMetadata(m_currentFilePath, p1Meta);
            }
        }
    }
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("图像已经显示"));
    double startSec = 0.0;
    double endSec = 0.0;
    if (m_isCueMode && m_currentCueSheet.has_value()) {
        if (m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
            const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
            startSec = t.getStartSeconds();
            endSec = t.getEndSeconds();
        }
    }
    auto rawProvider = new PlayerFfmpegProvider(
        m_currentFilePath,
        m_currentTrackIdx,
        m_currentChannelIdx,
        startSec,
        endSec,
        16 * 1024 * 1024
    );
    if (rawProvider->isValid()) {
        emit playerProviderReady(QSharedPointer<XPlayerProvider>(rawProvider), m_currentMetadata.durationSec);
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("播放器已就绪"));
    }
    else {
        delete rawProvider;
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("播放器初始化失败"));
    }
    QString displayTitle;
    QString displayArtist;
    if (m_isCueMode && m_currentCueSheet.has_value() && m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
        const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
        displayTitle = t.title;
        displayArtist = t.performer.isEmpty() ? m_currentCueSheet->albumPerformer : t.performer;
    }
    else {
        displayTitle = m_currentMetadata.title;
        displayArtist = m_currentMetadata.artist;
    }
    if (displayTitle.isEmpty()) {
        displayTitle = QFileInfo(m_currentFilePath).completeBaseName();
    }
    if (displayArtist.isEmpty()) {
        displayArtist = "AudioFFT";
    }
    emit mediaInfoChanged(displayTitle, displayArtist);
}
void BatchPreviewStreamingWidget::onProcessingFailed(const QString& msg) {
    setBaseControlsEnabled(true);
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("处理失败：") + msg);
    if (msg == tr("无法打开音频文件")) {
        return;
    }
    QMessageBox msgBox(QMessageBox::Critical, tr("流式处理失败"), msg, QMessageBox::Ok, this);
    msgBox.setButtonText(QMessageBox::Ok, tr("确定"));
    msgBox.exec();
}
void BatchPreviewStreamingWidget::onP1FileReleased(const QString& filePath) {
    if (m_pendingPreemptFile == filePath) {
        m_pendingPreemptFile.clear();
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("启动前台流式处理"));
        startStream();
    }
}
void BatchPreviewStreamingWidget::onTrackActionTriggered(int trackIdx) {
    if (m_isCueMode) {
        if (!m_currentCueSheet.has_value()) return;
        if (trackIdx < 0 || trackIdx >= m_currentCueSheet->tracks.size()) return;
        if (trackIdx == m_currentCueTrackIndex) return;
        m_currentCueTrackIndex = trackIdx;
        const auto& t = m_currentCueSheet->tracks[trackIdx];
        QString performer = t.performer;
        if (performer.isEmpty()) performer = m_currentCueSheet->albumPerformer;
        m_btnTrack->setText(QString(tr("分轨:%1")).arg(t.number, 2, 10, QChar('0')));
        emit logMessageGenerated("-----------------------------------------------------------------------");
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("切换分轨：%1 - %2 - %3")
            .arg(t.number, 2, 10, QChar('0'))
            .arg(performer)
            .arg(t.title));
        QString trackAudioFile = findAudioFileForCue(m_originalCueFilePath, t.audioFilename);
        if (!trackAudioFile.isEmpty() && trackAudioFile != m_currentFilePath) {
            m_currentFilePath = trackAudioFile;
            emit filePathChanged(m_currentFilePath);
            emit logMessageGenerated(tr("        [关联] 自动加载文件：%1").arg(QFileInfo(m_currentFilePath).fileName()));
        }
        startStream();
        return;
    }
    int targetPhysicalIndex = (trackIdx == -1) ? m_currentMetadata.defaultTrackIndex : trackIdx;
    int currentPhysicalIndex = m_currentMetadata.currentTrackIndex;
    if (targetPhysicalIndex == currentPhysicalIndex) {
        if (trackIdx == -1) m_btnTrack->setText(tr("音轨:自动"));
        else m_btnTrack->setText(QString(tr("音轨:%1")).arg(trackIdx));
        return;
    }
    m_currentTrackIdx = trackIdx;
    m_currentChannelIdx = -1;
    m_btnChannel->setText(tr("声道:合并"));
    emit logMessageGenerated("-----------------------------------------------------------------------");
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("切换音轨"));
    startStream();
}
void BatchPreviewStreamingWidget::onChannelActionTriggered(int channelIdx) {
    if (m_currentChannelIdx == channelIdx) return;
    m_currentChannelIdx = channelIdx;
    emit logMessageGenerated("-----------------------------------------------------------------------");
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("切换声道"));
    startStream();
}
void BatchPreviewStreamingWidget::onOpenFileClicked() {
    const QString fileFilter = tr("所有文件 (*.*)");
    QString path = QFileDialog::getOpenFileName(this, tr("打开文件"), m_lastOpenPath, fileFilter);
    if (!path.isEmpty()) {
        m_lastOpenPath = QFileInfo(path).path();
        handleFileOpen(path);
    }
}
void BatchPreviewStreamingWidget::onSaveClicked() {
    QImage fullImage = m_viewer->getFullSpectrogram();
    if (fullImage.isNull() || fullImage.width() <= 1) {
        QMessageBox msgBox(QMessageBox::Warning, tr("提示"), tr("没有可保存的图像"), QMessageBox::Ok, this);
        msgBox.setButtonText(QMessageBox::Ok, tr("确定"));
        msgBox.exec();
        return;
    }
    QImage imageToSave = fullImage;
    bool wasIndexed = (imageToSave.format() == QImage::Format_Indexed8);
    QList<QRgb> colorTable = wasIndexed ? imageToSave.colorTable() : QList<QRgb>();
    if (m_currentHeight != imageToSave.height())
        imageToSave = imageToSave.scaled(
            imageToSave.width(),
            m_currentHeight,
            Qt::IgnoreAspectRatio,
            Qt::FastTransformation
        );
    if (m_widthLimitEnabled && imageToSave.width() > m_widthLimitValue)
        imageToSave = imageToSave.scaled(
            m_widthLimitValue,
            imageToSave.height(),
            Qt::IgnoreAspectRatio,
            Qt::FastTransformation
        );
    if (wasIndexed && imageToSave.format() != QImage::Format_Indexed8) {
        imageToSave = imageToSave.convertToFormat(QImage::Format_Indexed8, colorTable);
    }
    bool drawComponents = m_btnComponents->isChecked();
    int finalW = imageToSave.width();
    int finalH = imageToSave.height();
    if (drawComponents) {
        finalW += BatchPreviewStreamingConfig::IMAGE_SAVE_LEFT_MARGIN + BatchPreviewStreamingConfig::IMAGE_SAVE_RIGHT_MARGIN;
        finalH += BatchPreviewStreamingConfig::IMAGE_SAVE_TOP_MARGIN + BatchPreviewStreamingConfig::IMAGE_SAVE_BOTTOM_MARGIN;
    }
    bool jpgAvail = (finalW <= BatchPreviewStreamingConfig::JPEG_MAX_DIMENSION && finalH <= BatchPreviewStreamingConfig::JPEG_MAX_DIMENSION);
    bool webpAvail = (finalW <= BatchPreviewStreamingConfig::IMAGE_WEBP_MAX_DIMENSION && finalH <= BatchPreviewStreamingConfig::IMAGE_WEBP_MAX_DIMENSION);
    bool avifAvail = (finalW <= BatchPreviewStreamingConfig::IMAGE_AVIF_MAX_DIMENSION && finalH <= BatchPreviewStreamingConfig::IMAGE_AVIF_MAX_DIMENSION);
    QString defaultBaseName;
    QFileInfo fi(m_currentFilePath);
    QString sourceExtension = fi.suffix();
    if (m_isCueMode && m_currentCueSheet.has_value() &&
        m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
        const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
        QString performer = t.performer;
        if (performer.isEmpty()) performer = m_currentCueSheet->albumPerformer;
        if (!performer.isEmpty() && !t.title.isEmpty()) {
            defaultBaseName = QString("%1 - %2").arg(performer).arg(t.title);
        } else if (!t.title.isEmpty()) {
            defaultBaseName = t.title;
        } else {
            defaultBaseName = fi.completeBaseName();
        }
        if (!sourceExtension.isEmpty()) {
            defaultBaseName += "." + sourceExtension;
        }
        defaultBaseName.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    }
    else {
        defaultBaseName = fi.fileName();
    }
    ImageExportDialog dialog(m_lastSavePath, defaultBaseName, jpgAvail, webpAvail, avifAvail, this);
    if (dialog.exec() == QDialog::Accepted) {
        QString outPath = dialog.getSelectedFilePath();
        m_lastSavePath = QFileInfo(outPath).path();
        if (QFile::exists(outPath)) {
            QMessageBox msgBox(QMessageBox::Question, tr("覆盖"), tr("文件已存在，是否覆盖？"), QMessageBox::Yes | QMessageBox::No, this);
            msgBox.setButtonText(QMessageBox::Yes, tr("是"));
            msgBox.setButtonText(QMessageBox::No, tr("否"));
            msgBox.setDefaultButton(QMessageBox::No);
            if (msgBox.exec() != QMessageBox::Yes) {
                return;
            }
        }
        QString fmt = dialog.getSelectedFormatIdentifier();
        int quality = dialog.qualityLevel();
        bool grid = m_btnGrid->isChecked();
        setBaseControlsEnabled(false);
        if (m_btnSave) m_btnSave->setText(tr("保存中"));
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("正在保存图像"));
        double durationSec = m_currentMetadata.durationSec;
        QString preciseDurationStr = m_preciseDurationStr;
        int sampleRate = m_currentMetadata.sampleRate;
        CurveType curveType = m_currentCurveType;
        double minDb = m_currentMinDb;
        double maxDb = m_currentMaxDb;
        QString paletteId = m_currentPaletteId;
        bool paletteInverted = m_paletteInverted;
        bool paletteNegative = m_paletteNegative;
        QFuture<bool> future = QtConcurrent::run([imageToSave, defaultBaseName, durationSec, grid, preciseDurationStr, sampleRate, curveType, minDb, maxDb, paletteId, paletteInverted, paletteNegative, drawComponents, fmt, outPath, quality]() {
            FullLoadPainter painter;
            QImage finalImage = painter.drawFinalImage(
                imageToSave, defaultBaseName, durationSec, grid, preciseDurationStr, sampleRate,
                curveType, minDb, maxDb, paletteId, paletteInverted, paletteNegative, drawComponents
            );
            if (finalImage.isNull()) return false;
            auto encoder = ImageEncoderFactory::createEncoder(fmt);
            return encoder ? encoder->EncodeAndSave(finalImage, outPath, quality) : false;
        });
        auto watcher = new QFutureWatcher<bool>(this);
        connect(watcher, &QFutureWatcher<bool>::finished, this, [=]() {
            setBaseControlsEnabled(true);
            if (m_btnSave) m_btnSave->setText(tr("保存"));
            if (watcher->result()) {
                emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("保存成功：%1").arg(outPath));
                QMessageBox msgBox(QMessageBox::Information, tr("成功"), tr("保存成功"), QMessageBox::Ok, this);
                msgBox.setButtonText(QMessageBox::Ok, tr("确定"));
                msgBox.exec();
            }
            else {
                emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("保存失败"));
                QMessageBox msgBox(QMessageBox::Critical, tr("失败"), tr("保存图像失败"), QMessageBox::Ok, this);
                msgBox.setButtonText(QMessageBox::Ok, tr("确定"));
                msgBox.exec();
            }
            watcher->deleteLater();
        });
        watcher->setFuture(future);
    }
}
void BatchPreviewStreamingWidget::updateAutoPrecision() {
    if (!m_isAutoPrecision) return;
    if (m_currentMetadata.sampleRate <= 0) {
        m_btnInterval->setText(tr("精度:自动"));
        return;
    }
    int fftSize = getRequiredFftSize(m_currentHeight);
    double val = static_cast<double>(fftSize) / static_cast<double>(m_currentMetadata.sampleRate);
    m_btnInterval->setText(QString(tr("精度:%1")).arg(val, 0, 'f', 3));
    m_currentInterval = val;
}
void BatchPreviewStreamingWidget::setPlayheadPosition(double seconds) {
    if (m_viewer) {
        m_viewer->setPlayheadPosition(seconds);
    }
}
void BatchPreviewStreamingWidget::setPlayheadVisible(bool visible) {
    if (m_viewer) {
        m_viewer->setPlayheadVisible(visible);
    }
}
void BatchPreviewStreamingWidget::loadFile(const QString& filePath) {
    handleFileOpen(filePath);
}
void BatchPreviewStreamingWidget::handleFileOpen(const QString& filePath) {
    if (filePath.isEmpty()) return;
    bool isCue = filePath.endsWith(".cue", Qt::CaseInsensitive);
    if (isCue && m_isCueMode && filePath == m_originalCueFilePath) { return; }
    else if (!isCue && !m_isCueMode && filePath == m_currentFilePath) { return; }
    handoffP1AssetToCache();
    emit playerProviderReady(nullptr, 0.0);
    emit logMessageGenerated("=======================================================================");
    m_currentFingerprint = generateFingerprint();
    if (isCue) {
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("启动前台流式处理"));
        auto sheetOpt = CueParser::parse(filePath);
        if (!sheetOpt.has_value()) {
            QMessageBox::critical(this, tr("解析失败"), tr("无法解析 CUE 文件"));
            return;
        }
        CueSheet sheet = sheetOpt.value();
        QString audioPath = findAudioFileForCue(filePath, sheet.audioFilename);
        emit logMessageGenerated(tr("    文件信息："));
        emit logMessageGenerated(tr("        [路径] %1").arg(filePath));
        emit logMessageGenerated(tr("        [歌手] %1").arg(sheet.albumPerformer));
        emit logMessageGenerated(tr("        [专辑] %1").arg(sheet.albumTitle));
        emit logMessageGenerated(tr("        [日期] %1").arg(sheet.year));
        emit logMessageGenerated(tr("        [关联] %1").arg(audioPath.isEmpty() ? tr("未找到关联文件") : QFileInfo(audioPath).fileName()));
        if (audioPath.isEmpty()) {
            QMessageBox msgBox(QMessageBox::Critical, tr("文件缺失"),
                tr("无法找到 CUE 对应的音频文件。\n目标: %1").arg(sheet.audioFilename),
                QMessageBox::Ok, this);
            msgBox.setButtonText(QMessageBox::Ok, tr("确定"));
            msgBox.exec();
            return;
        }
        m_isCueMode = true;
        m_currentCueSheet = sheet;
        m_originalCueFilePath = filePath;
        m_currentFilePath = audioPath;
        emit filePathChanged(filePath);
        updateTrackMenuFromCue();
        m_currentCueTrackIndex = 0;
        int dispNum = sheet.tracks.empty() ? 1 : sheet.tracks[0].number;
        m_btnTrack->setText(QString(tr("分轨:%1")).arg(dispNum, 2, 10, QChar('0')));
        m_currentTrackIdx = -1;
        m_currentChannelIdx = -1;
        m_btnChannel->setText(tr("声道:合并"));
        startStream();
    }
    else {
        m_isCueMode = false;
        m_currentCueSheet.reset();
        m_originalCueFilePath.clear();
        m_currentFilePath = filePath;
        emit filePathChanged(filePath);
        m_currentTrackIdx = -1;
        m_currentChannelIdx = -1;
        m_btnTrack->setText(tr("音轨:自动"));
        m_btnChannel->setText(tr("声道:合并"));
        if (!m_pendingPreemptFile.isEmpty() && m_bpbsProcessor) {
            m_bpbsProcessor->clearP1File();
            m_pendingPreemptFile.clear();
        }
        if (m_p1Asset && m_p1Asset->filePath == filePath && m_p1Asset->fingerprint == m_currentFingerprint) {
            emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("读取前台缓存"));
            applyAssetToViewer(m_p1Asset);
            return;
        }
        if (m_bpbsCache) {
            BPBS_AssetPtr promotedAsset = m_bpbsCache->find(filePath, m_currentFingerprint);
            if (promotedAsset && promotedAsset->hasL0()) {
                emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("读取后台缓存"));
                m_p1Asset = std::make_shared<BPBS_Asset>(*promotedAsset);
                applyAssetToViewer(m_p1Asset);
                return;
            }
        }
        if (m_bpbsProcessor) {
            auto preemptResult = m_bpbsProcessor->requestPreempt(filePath);
            if (preemptResult == BPBS_PreemptResult::Preempted_HDD) {
                emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("等待后台关闭文件"));
                m_pendingPreemptFile = filePath;
                m_viewer->setLoadingState(true);
                return;
            }
            else if (preemptResult == BPBS_PreemptResult::Preempted_SSD) {
                emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("前台并发读取文件"));
            }
        }
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("启动前台流式处理"));
        startStream();
    }
}
QString BatchPreviewStreamingWidget::findAudioFileForCue(const QString& cuePath, const QString& cueAudioTarget) {
    QFileInfo cueInfo(cuePath);
    QDir dir = cueInfo.dir();
    QString directPath = dir.filePath(cueAudioTarget);
    if (!cueAudioTarget.isEmpty() && QFile::exists(directPath)) {
        return directPath;
    }
    QStringList allFiles = dir.entryList(QDir::Files | QDir::NoDotAndDotDot);
    if (!cueAudioTarget.isEmpty()) {
        for (const QString& f : allFiles) {
            if (f.compare(cueAudioTarget, Qt::CaseInsensitive) == 0) {
                return dir.filePath(f);
            }
        }
    }
    QStringList filters = {"flac", "ape", "wav", "dsf", "dff", "tak", "tta", "mp3", "m4a"};
    QString cueBaseName = cueInfo.completeBaseName();
    for (const QString& f : allFiles) {
        QFileInfo fi(f);
        if (fi.completeBaseName().compare(cueBaseName, Qt::CaseInsensitive) == 0) {
            if (filters.contains(fi.suffix().toLower())) {
                return dir.filePath(f);
            }
        }
    }
    QStringList audioFiles;
    for (const QString& f : allFiles) {
        QFileInfo fi(f);
        if (filters.contains(fi.suffix().toLower())) {
            audioFiles.append(dir.filePath(f));
        }
    }
    if (audioFiles.size() == 1) {
        return audioFiles.first();
    }
    return QString();
}
void BatchPreviewStreamingWidget::updateTrackMenuFromCue() {
    if (!m_currentCueSheet.has_value()) return;
    QMenu* trackMenu = m_btnTrack->menu();
    trackMenu->clear();
    const auto& tracks = m_currentCueSheet->tracks;
    for (int i = 0; i < tracks.size(); ++i) {
        const auto& t = tracks[i];
        QString performer = t.performer;
        if (performer.isEmpty()) performer = m_currentCueSheet->albumPerformer;
        QString label = QString("%1: %2 - %3")
            .arg(t.number, 2, 10, QChar('0'))
            .arg(performer)
            .arg(t.title);
        QAction* act = trackMenu->addAction(label);
        connect(act, &QAction::triggered, this, [=]() {
            onTrackActionTriggered(i);
        });
    }
}
void BatchPreviewStreamingWidget::updateCrosshairStyle(const CrosshairStyle& style, bool enabled) {
    if (m_viewer) {
        m_viewer->setCrosshairStyle(style);
        m_viewer->setCrosshairEnabled(enabled);
    }
}
void BatchPreviewStreamingWidget::updateSpectrumProfileStyle(bool visible, const QColor& color, int lineWidth, bool filled, int alpha, SpectrumProfileType type, SpectrumProfileDirection direction, int amplitudeScale) {
    if (m_viewer) {
        m_viewer->setSpectrumProfileStyle(visible, color, lineWidth, filled, alpha, type, direction, amplitudeScale);
    }
}
void BatchPreviewStreamingWidget::updatePlayheadStyle(const PlayheadStyle& style) {
    if (m_viewer) {
        m_viewer->setPlayheadStyle(style);
    }
}
void BatchPreviewStreamingWidget::setProfileFrameRate(int fps) {
    if (m_viewer) {
        m_viewer->setProfileFrameRate(fps);
    }
}
void BatchPreviewStreamingWidget::updateProbeConfig(DataSourceType spectrumSrc, DataSourceType probeSrc, int precision) {
    if (m_viewer) {
        m_viewer->setDataConfig(spectrumSrc, probeSrc, precision);
    }
}
void BatchPreviewStreamingWidget::setIndicatorVisibility(bool showFreq, bool showTime, bool showDb) {
    if (m_viewer) {
        m_viewer->setIndicatorVisibility(showFreq, showTime, showDb);
    }
}
void BatchPreviewStreamingWidget::applyGlobalPreferences(const GlobalPreferences& prefs, bool silent) {
    SpectrogramWidgetBase::applyGlobalPreferences(prefs, silent);
    if (m_viewer) {
        m_viewer->setAutoExpandOnPlay(prefs.autoExpandOnPlay);
        m_viewer->setShowGrid(prefs.showGrid);
        m_viewer->setComponentsVisible(prefs.showComponents);
        m_viewer->setVerticalZoomEnabled(prefs.enableZoom);
        m_viewer->setPalette(prefs.paletteId, prefs.paletteInverted, prefs.paletteNegative);
        m_viewer->setMinDb(prefs.minDb);
        m_viewer->setMaxDb(prefs.maxDb);
        m_viewer->setCurveType(prefs.curveType);
        m_viewer->setDataConfig(prefs.spectrumSource, prefs.probeSource, prefs.probeDbPrecision);
        m_viewer->setGpuEnabled(prefs.enableGpuAcceleration);
        m_viewer->setSpectrumProfileStyle(
            prefs.showSpectrumProfile,
            prefs.spectrumProfileColor,
            prefs.spectrumProfileLineWidth,
            prefs.spectrumProfileFilled,
            prefs.spectrumProfileFillAlpha,
            prefs.spectrumProfileType,
            prefs.spectrumProfileDirection,
            prefs.spectrumProfileScale
        );
    }
    if (m_bpbsProcessor) {
        m_bpbsProcessor->updatePreviewSettings(getCurrentExportSettings());
    }
    m_currentFingerprint = generateFingerprint();
}
void BatchPreviewStreamingWidget::setAutoExpandOnPlay(bool enabled) {
    if (m_viewer) {
        m_viewer->setAutoExpandOnPlay(enabled);
    }
}
void BatchPreviewStreamingWidget::tryAutoExpand(bool isExternalOpen) {
    if (m_viewer) {
        m_viewer->tryAutoExpand(isExternalOpen);
    }
}
void BatchPreviewStreamingWidget::abortAutoExpand() {
    if (m_viewer) {
        m_viewer->abortAutoExpand();
    }
}
BPBS_CalcParams BatchPreviewStreamingWidget::currentCalcParams() const {
    BPBS_CalcParams cp;
    cp.imageHeight = m_currentHeight;
    cp.timeInterval = m_isAutoPrecision ? 0.0 : m_currentInterval;
    cp.windowType = m_currentWindowType;
    cp.curveType = m_currentCurveType;
    cp.minDb = m_currentMinDb;
    cp.maxDb = m_currentMaxDb;
    return cp;
}
uint64_t BatchPreviewStreamingWidget::generateFingerprint() const {
    return currentCalcParams().toFingerprint();
}
void BatchPreviewStreamingWidget::applyAssetToViewer(BPBS_AssetPtr asset) {
    if (!asset || asset->l0_image.isNull()) return;
    m_currentMetadata.filePath = asset->metadata.filePath;
    m_currentMetadata.formatName = asset->metadata.formatName;
    m_currentMetadata.codecName = asset->metadata.codecName;
    double exactDuration = (asset->metadata.preciseDurationSeconds > 0.0) ? asset->metadata.preciseDurationSeconds : asset->metadata.durationSeconds;
    qint64 exactBitrate = (asset->metadata.preciseBitrateBps > 0.0) ? static_cast<qint64>(std::llround(asset->metadata.preciseBitrateBps)) : asset->metadata.bitrateBps;
    m_currentMetadata.durationSec = exactDuration;
    m_currentMetadata.sampleRate = asset->metadata.sampleRateHz;
    m_currentMetadata.bitRate = exactBitrate;
    m_currentMetadata.bitrate = exactBitrate;
    m_currentMetadata.preciseDurationMicroseconds = asset->metadata.durationMicroseconds;
    m_currentMetadata.sourceBitDepth = asset->metadata.sourceBitDepth;
    m_currentMetadata.title = asset->metadata.title;
    m_currentMetadata.artist = asset->metadata.artist;
    m_currentMetadata.album = asset->metadata.album;
    m_currentMetadata.defaultTrackIndex = asset->metadata.defaultTrackIndex;
    m_currentMetadata.currentTrackIndex = asset->trackIndex;
    m_currentMetadata.tracks.clear();
    for (const auto& t : asset->metadata.tracks) {
        BatchPreviewStreamingTypes::FastAudioTrack st;
        st.index = t.index;
        st.channels = t.channels;
        st.channelLayout = t.channelLayout;
        st.channelNames = t.channelNames;
        QString codecStr = t.codecName.isEmpty() ? "UNKNOWN" : t.codecName;
        st.name = tr("音轨 %1: %2 (%3声道)").arg(t.index).arg(codecStr).arg(t.channels);
        m_currentMetadata.tracks.append(st);
    }
    m_currentTrackIdx = asset->trackIndex;
    m_currentChannelIdx = asset->channelIndex;
    m_currentHeight = asset->calcParams.imageHeight;
    m_currentWindowType = asset->calcParams.windowType;
    m_currentCurveType = asset->calcParams.curveType;
    m_currentMinDb = asset->calcParams.minDb;
    m_currentMaxDb = asset->calcParams.maxDb;
    m_isAutoPrecision = (asset->calcParams.timeInterval <= 1e-9);
    m_currentInterval = asset->calcParams.timeInterval;
    m_btnHeight->setText(QString(tr("高度:%1")).arg(m_currentHeight));
    m_btnWindow->setText(tr("窗口:") + getWindowName(m_currentWindowType));
    m_btnCurve->setText(tr("映射:") + getCurveName(m_currentCurveType));
    m_btndB->setText(QString(tr("dB:%1~%2")).arg(m_currentMaxDb).arg(m_currentMinDb));
    int fftSize = getRequiredFftSize(m_currentHeight);
    if (m_isAutoPrecision) {
        if (m_currentMetadata.sampleRate > 0) {
            double val = static_cast<double>(fftSize) / m_currentMetadata.sampleRate;
            m_btnInterval->setText(QString(tr("精度:%1")).arg(val, 0, 'f', 3));
        } else {
            m_btnInterval->setText(tr("精度:自动"));
        }
    } else {
        m_btnInterval->setText(QString(tr("精度:%1")).arg(m_currentInterval));
    }
    auto setListSelection = [](QListWidget* list, int val) {
        if (!list) return;
        list->blockSignals(true);
        auto items = list->findItems(QString::number(val), Qt::MatchExactly);
        if (!items.isEmpty()) {
            list->setCurrentItem(items.first());
            list->scrollToItem(items.first(), QAbstractItemView::PositionAtCenter);
        }
        list->blockSignals(false);
    };
    setListSelection(m_listDbMax, (int)m_currentMaxDb);
    setListSelection(m_listDbMin, (int)m_currentMinDb);
    if (!m_isCueMode) {
        QMenu* trackMenu = m_btnTrack->menu();
        trackMenu->clear();
        QAction* actAuto = trackMenu->addAction(tr("自动选择"));
        connect(actAuto, &QAction::triggered, this, [=]() {
            m_btnTrack->setText(tr("音轨:自动"));
            onTrackActionTriggered(-1);
        });
        for (const auto& trk : m_currentMetadata.tracks) {
            QAction* act = trackMenu->addAction(trk.name);
            connect(act, &QAction::triggered, this, [=]() {
                m_btnTrack->setText(QString(tr("音轨:%1")).arg(trk.index));
                onTrackActionTriggered(trk.index);
            });
        }
        if (asset->trackIndex >= 0) {
            m_btnTrack->setText(QString(tr("音轨:%1")).arg(asset->trackIndex));
        } else {
            m_btnTrack->setText(tr("音轨:自动"));
        }
    }
    QMenu* chMenu = m_btnChannel->menu();
    chMenu->clear();
    QAction* actMix = chMenu->addAction(tr("合并所有声道"));
    connect(actMix, &QAction::triggered, this, [=]() {
        m_btnChannel->setText(tr("声道:合并"));
        onChannelActionTriggered(-1);
    });
    for (const auto& trk : m_currentMetadata.tracks) {
        int evalIdx = (m_currentMetadata.currentTrackIndex == -1) ? m_currentMetadata.defaultTrackIndex : m_currentMetadata.currentTrackIndex;
        if (trk.index == evalIdx) {
            for (int i = 0; i < trk.channels; ++i) {
                QString name = (i < trk.channelNames.size()) ? trk.channelNames[i] : QString::number(i + 1);
                QAction* act = chMenu->addAction(name);
                connect(act, &QAction::triggered, this, [=]() {
                    m_btnChannel->setText(tr("声道:") + name);
                    onChannelActionTriggered(i);
                });
                if (i == m_currentChannelIdx) {
                    m_btnChannel->setText(tr("声道:") + name);
                }
            }
            break;
        }
    }
    if (m_currentChannelIdx == -1) m_btnChannel->setText(tr("声道:合并"));
    m_viewer->setCurveType(m_currentCurveType);
    m_viewer->setMinDb(m_currentMinDb);
    m_viewer->setMaxDb(m_currentMaxDb);
    QImage displayImage = asset->l0_image;
    if (!displayImage.isNull() && displayImage.format() == QImage::Format_Indexed8) {
        displayImage.setColorTable(ColorPaletteFactory::instance().getPalette(m_currentPaletteId, m_paletteInverted, m_paletteNegative));
    }
    m_preciseDurationStr = BatchPreviewStreamingUtils::formatPreciseDuration(m_currentMetadata.preciseDurationMicroseconds);
    m_viewer->setAudioProperties(m_currentMetadata.durationSec, m_preciseDurationStr, m_currentMetadata.sampleRate);
    m_viewer->initCanvas(displayImage.width(), displayImage.height());
    m_viewer->appendChunk(displayImage);
    m_viewer->setFinished();
    setBaseControlsEnabled(true);
    emit logMessageGenerated(tr("    文件信息："));
    emit logMessageGenerated(tr("        [路径] %1").arg(asset->metadata.filePath));
    emit logMessageGenerated(tr("        [大小] %1").arg(BatchPreviewStreamingUtils::formatSize(asset->metadata.fileSizeBytes)));
    long long totalSec = static_cast<long long>(asset->metadata.durationSeconds);
    int hours = totalSec / 3600;
    int minutes = (totalSec % 3600) / 60;
    int seconds = totalSec % 60;
    QString durStr = (hours > 0) ? tr("%1:%2:%3").arg(hours).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'))
                                 : tr("%1:%2").arg(minutes).arg(seconds, 2, 10, QChar('0'));
    emit logMessageGenerated(tr("        [时长] %1").arg(durStr));
    emit logMessageGenerated(tr("        [采样率] %1 Hz").arg(asset->metadata.sampleRateHz));
    emit logMessageGenerated(tr("        [码率] %1 kb/s").arg(asset->metadata.bitrateBps / 1000));
    emit logMessageGenerated(tr("        [位深] %1 bit").arg(asset->metadata.sourceBitDepth));
    emit logMessageGenerated(tr("        [编码] %1").arg(asset->metadata.codecName));
    emit logMessageGenerated(tr("        [封装] %1").arg(asset->metadata.formatName));
    for (const auto& trk : asset->metadata.tracks) {
        QString currentMark = (trk.index == asset->trackIndex) ? "◀   " : "     ";
        emit logMessageGenerated(tr("        [音轨] %1 %2 %3 (%4) %5声道")
            .arg(trk.index).arg(currentMark).arg(trk.codecName).arg(trk.channelLayout).arg(trk.channels));
    }
    emit logMessageGenerated(tr("    元数据："));
    if (!asset->metadata.title.isEmpty()) emit logMessageGenerated(tr("        [标题] %1").arg(asset->metadata.title));
    if (!asset->metadata.artist.isEmpty()) emit logMessageGenerated(tr("        [歌手] %1").arg(asset->metadata.artist));
    if (!asset->metadata.album.isEmpty()) emit logMessageGenerated(tr("        [专辑] %1").arg(asset->metadata.album));
    if (!asset->metadata.track.isEmpty()) emit logMessageGenerated(tr("        [轨道] %1").arg(asset->metadata.track));
    if (!asset->metadata.date.isEmpty()) emit logMessageGenerated(tr("        [日期] %1").arg(asset->metadata.date));
    emit logMessageGenerated(tr("    音频解码："));
    emit logMessageGenerated(tr("        [计算精度] %1 位浮点数").arg(asset->metadata.sourceBitDepth > 32 ? 64 : 32));
    if (asset->metadata.totalSamples > 0) {
        emit logMessageGenerated(QString(tr("        [总样本数] %1")).arg(asset->metadata.totalSamples));
    }
    if (asset->metadata.totalAudioBytes > 0) {
        emit logMessageGenerated(tr("        [音频大小] %1").arg(BatchPreviewStreamingUtils::formatSizeWithBytes(asset->metadata.totalAudioBytes)));
    }
    if (!asset->metadata.preciseDurationText.isEmpty()) {
        emit logMessageGenerated(QString(tr("        [音频时长] %1")).arg(asset->metadata.preciseDurationText));
    } else if (asset->metadata.sampleRateHz > 0 && asset->metadata.totalSamples > 0) {
        emit logMessageGenerated(QString(tr("        [音频时长] %1")).arg(BatchPreviewStreamingUtils::formatSamplesDuration(asset->metadata.totalSamples, asset->metadata.sampleRateHz)));
    }
    if (!asset->metadata.preciseBitrateKbpsText.isEmpty()) {
        emit logMessageGenerated(QString(tr("        [音频码率] %1 kb/s")).arg(asset->metadata.preciseBitrateKbpsText));
    }
    emit logMessageGenerated(tr("    傅里叶变换："));
    emit logMessageGenerated(tr("        [FFT点数] %1").arg(fftSize));
    emit logMessageGenerated(tr("        [窗函数] %1").arg(FFTWindowFunctions::getName(asset->calcParams.windowType)));
    QString precisionStr;
    if (m_isAutoPrecision) {
        double effInt = (m_currentMetadata.sampleRate > 0) ? (static_cast<double>(fftSize) / m_currentMetadata.sampleRate) : 0.1;
        precisionStr = tr("%1 秒 (自动)").arg(effInt, 0, 'g', 9);
    } else {
        precisionStr = QString::number(asset->calcParams.timeInterval, 'g', 9) + tr(" 秒");
    }
    emit logMessageGenerated(tr("        [时间精度] %1").arg(precisionStr));
    double effIntervalSec = m_isAutoPrecision ? ((m_currentMetadata.sampleRate > 0) ? (static_cast<double>(fftSize) / m_currentMetadata.sampleRate) : 0.1) : asset->calcParams.timeInterval;
    int hopSize = std::max(1, static_cast<int>(m_currentMetadata.sampleRate * effIntervalSec + 0.5));
    emit logMessageGenerated(tr("        [步进]  %1 采样点").arg(hopSize));
    emit logMessageGenerated(tr("        [计算精度] %1 位浮点数").arg(asset->metadata.sourceBitDepth > 32 ? 64 : 32));
    emit logMessageGenerated(tr("    图像："));
    emit logMessageGenerated(tr("        [映射] %1").arg(MappingCurves::getName(asset->calcParams.curveType)));
    QString palName = m_currentPaletteId;
    auto availPals = ColorPaletteFactory::instance().getAvailablePalettes();
    for (const auto& p : availPals) {
        if (p.first == m_currentPaletteId) {
            palName = QString("%1 %2").arg(p.first, p.second);
            break;
        }
    }
    QString palFlags;
    if (m_paletteInverted) palFlags += tr("(反向)");
    if (m_paletteNegative) palFlags += tr("(反相)");
    emit logMessageGenerated(tr("        [配色] %1 %2").arg(palName).arg(palFlags));
    emit logMessageGenerated(tr("        [ dB ] %1 ~ %2").arg(asset->calcParams.minDb).arg(asset->calcParams.maxDb));
    emit logMessageGenerated(QString(tr("        [分辨率] %1×%2")).arg(asset->l0_image.width()).arg(asset->calcParams.imageHeight));
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("图像已经显示"));
    double startSec = 0.0;
    double endSec = 0.0;
    if (m_isCueMode && m_currentCueSheet.has_value()) {
        if (m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
            const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
            startSec = t.getStartSeconds();
            endSec = t.getEndSeconds();
        }
    }
    auto rawProvider = new PlayerFfmpegProvider(
        m_currentFilePath,
        m_currentTrackIdx,
        m_currentChannelIdx,
        startSec,
        endSec,
        16 * 1024 * 1024
    );
    if (rawProvider->isValid()) {
        emit playerProviderReady(QSharedPointer<XPlayerProvider>(rawProvider), m_currentMetadata.durationSec);
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("播放器已就绪"));
    } else {
        delete rawProvider;
        emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("播放器初始化失败"));
    }
    QString displayTitle;
    QString displayArtist;
    if (m_isCueMode && m_currentCueSheet.has_value() && m_currentCueTrackIndex >= 0 && m_currentCueTrackIndex < m_currentCueSheet->tracks.size()) {
        const auto& t = m_currentCueSheet->tracks[m_currentCueTrackIndex];
        displayTitle = t.title;
        displayArtist = t.performer.isEmpty() ? m_currentCueSheet->albumPerformer : t.performer;
    } else {
        displayTitle = m_currentMetadata.title;
        displayArtist = m_currentMetadata.artist;
    }
    if (displayTitle.isEmpty()) {
        displayTitle = QFileInfo(m_currentFilePath).completeBaseName();
    }
    if (displayArtist.isEmpty()) {
        displayArtist = "AudioFFT";
    }
    emit mediaInfoChanged(displayTitle, displayArtist);
}
QImage BatchPreviewStreamingWidget::downsampleIndexed8(const QImage& src, int targetW, int targetH) const {
    if (src.isNull() || src.format() != QImage::Format_Indexed8) return QImage();
    int srcW = src.width();
    int srcH = src.height();
    QImage dst(targetW, targetH, QImage::Format_Indexed8);
    dst.setColorTable(src.colorTable());
    for (int y = 0; y < targetH; ++y) {
        int srcY = (y * srcH) / targetH;
        uchar* dstLine = dst.scanLine(y);
        const uchar* srcLine = src.constScanLine(srcY);
        for (int x = 0; x < targetW; ++x) {
            int srcX = (x * srcW) / targetW;
            dstLine[x] = srcLine[srcX];
        }
    }
    return dst;
}
void BatchPreviewStreamingWidget::handoffP1AssetToCache() {
    if (m_p1Asset && m_bpbsCache && !m_isCueMode) {
        if (m_p1Asset->channelIndex == -1 &&
            m_p1Asset->trackIndex == m_currentMetadata.defaultTrackIndex)
        {
            emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("数据缓存后台"));
            auto currentB = m_bpbsProcessor ? m_bpbsProcessor->demandQueue().currentB() : QList<BPBS_DemandItem>{};
            m_bpbsCache->insert(m_p1Asset, currentB);
        }
    }
    m_p1Asset.reset();
    if (m_bpbsProcessor) {
        m_bpbsProcessor->clearP1File();
    }
}
BPBS_Settings BatchPreviewStreamingWidget::getCurrentExportSettings() const {
    BPBS_Settings s;
    s.imageHeight = m_currentHeight;
    s.timeInterval = m_isAutoPrecision ? 0.0 : m_currentInterval;
    s.windowType = m_currentWindowType;
    s.curveType = m_currentCurveType;
    s.paletteId = m_currentPaletteId;
    s.paletteInverted = m_paletteInverted;
    s.paletteNegative = m_paletteNegative;
    s.minDb = m_currentMinDb;
    s.maxDb = m_currentMaxDb;
    s.enableGrid = m_btnGrid->isChecked();
    s.enableComponents = m_btnComponents->isChecked();
    s.enableWidthLimit = m_widthLimitEnabled;
    s.maxWidth = m_widthLimitValue;
    return s;
}
void BatchPreviewStreamingWidget::startExport(const BPBS_Settings& exportSettings) {
    setBaseControlsEnabled(false);
    if (m_bpbsProcessor) {
        m_bpbsProcessor->freezeForExport();
    }
    double interval = (exportSettings.timeInterval <= 0.000000001) ? 0.0 : exportSettings.timeInterval;
    uint64_t exportFingerprint = exportSettings.calcParams().toFingerprint();
    emit logMessageGenerated("=======================================================================");
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("准备导出"));
    QHash<QString, BatchStreamPrecomputedPayload> payloads;
    if (exportFingerprint == m_currentFingerprint) {
        emit logMessageGenerated(tr("    [匹配] 导出参数匹配 开始收集缓存"));
        std::vector<BPBS_AssetPtr> assetsToExtract;
        if (m_p1Asset && m_p1Asset->hasL0() && m_p1Asset->fingerprint == m_currentFingerprint) {
            assetsToExtract.push_back(m_p1Asset);
        }
        if (m_bpbsCache) {
            auto cached = m_bpbsCache->popAllReady(m_currentFingerprint);
            assetsToExtract.insert(assetsToExtract.end(), cached.begin(), cached.end());
        }
        for (auto asset : assetsToExtract) {
            if (!asset || !asset->hasL0()) continue;
            BatchStreamPrecomputedPayload payload;
            payload.l0_image = asset->l0_image;
            payload.durationSec = asset->metadata.durationSeconds;
            payload.preciseDurationMicroseconds = asset->metadata.durationMicroseconds;
            payload.sampleRate = asset->metadata.sampleRateHz;
            payload.bitrate = asset->metadata.bitrateBps;
            payload.sourceBitDepth = asset->metadata.sourceBitDepth;
            payload.codecName = asset->metadata.codecName;
            payload.title = asset->metadata.title;
            payload.artist = asset->metadata.artist;
            payload.album = asset->metadata.album;
            payloads.insert(asset->filePath, payload);
        }
        emit logMessageGenerated(tr("    [匹配] 共找到 %1 个缓存数据").arg(payloads.size()));
    } else {
        emit logMessageGenerated(tr("    [不匹配] 导出参数不匹配 放弃收集缓存"));
    }
    if (m_bpbsCache) {
        m_bpbsCache->clear();
    }
    m_p1Asset.reset();
    m_viewer->reset();
    BatchStreamSettings bss;
    bss.threadCount = exportSettings.threadCount;
    bss.inputPath = exportSettings.inputPath;
    bss.outputPath = exportSettings.outputPath;
    bss.useMultiThreading = exportSettings.useMultiThreading;
    bss.includeSubfolders = exportSettings.includeSubfolders;
    bss.reuseSubfolderStructure = exportSettings.reuseSubfolderStructure;
    bss.imageHeight = exportSettings.imageHeight;
    bss.timeInterval = exportSettings.timeInterval;
    bss.windowType = exportSettings.windowType;
    bss.curveType = exportSettings.curveType;
    bss.paletteId = exportSettings.paletteId;
    bss.paletteInverted = exportSettings.paletteInverted;
    bss.paletteNegative = exportSettings.paletteNegative;
    bss.minDb = exportSettings.minDb;
    bss.maxDb = exportSettings.maxDb;
    bss.enableGrid = exportSettings.enableGrid;
    bss.enableComponents = exportSettings.enableComponents;
    bss.enableWidthLimit = exportSettings.enableWidthLimit;
    bss.maxWidth = exportSettings.maxWidth;
    bss.exportFormat = exportSettings.exportFormat;
    bss.qualityLevel = exportSettings.qualityLevel;
    bss.enableWhitelist = exportSettings.enableWhitelist;
    bss.whitelistExtensions = exportSettings.whitelistExtensions;
    bss.excludeVideoFiles = exportSettings.excludeVideoFiles;
    bss.categorizeByCodec = exportSettings.categorizeByCodec;
    emit logMessageGenerated(tr("    [移交] 移交至流式批量处理"));
    emit fullExportRequested(bss, payloads);
}
void BatchPreviewStreamingWidget::onFullExportFinished() {
    setBaseControlsEnabled(true);
    emit logMessageGenerated(BatchPreviewStreamingUtils::getCurrentTimestamp() + " " + tr("批量导出完成"));
    emit logMessageGenerated("=======================================================================");
    if (m_bpbsProcessor) {
        m_bpbsProcessor->unfreezeFromExport();
    }
    if (!m_currentFilePath.isEmpty()) {
        startStream();
    }
}