#include "GalleryColumnManager.h"
#include "GalleryColumnDefault.h"
#include "GalleryColumnSize.h"
#include "GalleryColumnDateTime.h"
#include "GalleryColumnBitrate.h"
#include "GalleryColumnSampleRate.h"
#include "GalleryColumnBitDepth.h"
#include <QDir>
#include <QCoreApplication>
#include <QSettings>
GalleryColumnManager& GalleryColumnManager::instance() {
    static GalleryColumnManager s_instance;
    return s_instance;
}
void GalleryColumnManager::initialize() {
    if (m_initialized) return;
    auto regDefault = [this](GalleryColumnType type, const QString& title, int align, GalleryColumnDefault::DisplayExtractor ext) {
        registerColumn(std::make_shared<GalleryColumnDefault>(type, title, align, ext));
    };
    regDefault(GalleryColumnType::Name, tr("名称"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.fileName; });
    regDefault(GalleryColumnType::Type, tr("类型"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.typeDescription; });
    regDefault(GalleryColumnType::FolderPath, tr("路径"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return QDir::toNativeSeparators(item.folderPath); });
    regDefault(GalleryColumnType::Duration, tr("时长"), Qt::AlignRight | Qt::AlignVCenter,
               [](const auto& item){ return item.formattedDuration; });
    regDefault(GalleryColumnType::Channels, tr("声道"), Qt::AlignRight | Qt::AlignVCenter,
               [](const auto& item){ return item.channels > 0 ? QString::number(item.channels) : QString(); });
    regDefault(GalleryColumnType::Codec, tr("编码"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.codecName; });
    regDefault(GalleryColumnType::Title, tr("标题"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.title; });
    regDefault(GalleryColumnType::Artist, tr("艺术家"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.artist; });
    regDefault(GalleryColumnType::Album, tr("专辑"), Qt::AlignLeft | Qt::AlignVCenter,
               [](const auto& item){ return item.album; });
    regDefault(GalleryColumnType::Track, tr("音轨"), Qt::AlignRight | Qt::AlignVCenter,
               [](const auto& item){ return item.track; });
    registerColumn(std::make_shared<GalleryColumnDateTime>(GalleryColumnType::DateModified, tr("修改日期")));
    registerColumn(std::make_shared<GalleryColumnDateTime>(GalleryColumnType::DateCreated, tr("创建日期")));
    registerColumn(std::make_shared<GalleryColumnSize>());
    registerColumn(std::make_shared<GalleryColumnBitrate>());
    registerColumn(std::make_shared<GalleryColumnSampleRate>());
    registerColumn(std::make_shared<GalleryColumnBitDepth>());
    loadAllConfigs();
    m_initialized = true;
}
void GalleryColumnManager::registerColumn(std::shared_ptr<XGalleryColumn> col) {
    if (col) {
        m_columns.insert(col->type(), col);
    }
}
QString GalleryColumnManager::getDisplayText(GalleryColumnType colType, const GalleryItemData& item) const {
    auto it = m_columns.constFind(colType);
    if (it != m_columns.constEnd()) {
        return it.value()->formatDisplay(item);
    }
    return QString();
}
QString GalleryColumnManager::getHeaderText(GalleryColumnType colType) const {
    auto it = m_columns.constFind(colType);
    return (it != m_columns.constEnd()) ? it.value()->headerText() : QString();
}
int GalleryColumnManager::getAlignment(GalleryColumnType colType) const {
    auto it = m_columns.constFind(colType);
    return (it != m_columns.constEnd()) ? it.value()->defaultAlignment() : (Qt::AlignLeft | Qt::AlignVCenter);
}
bool GalleryColumnManager::hasConfigMenu(GalleryColumnType colType) const {
    auto it = m_columns.constFind(colType);
    return (it != m_columns.constEnd()) ? it.value()->hasConfigMenu() : false;
}
QMenu* GalleryColumnManager::createConfigMenu(GalleryColumnType colType, QWidget* parent) {
    auto it = m_columns.find(colType);
    if (it != m_columns.end()) {
        return it.value()->createConfigMenu(parent);
    }
    return nullptr;
}
void GalleryColumnManager::loadAllConfigs() {
    QString configPath = QCoreApplication::applicationDirPath() + "/AudioFFT_Config.ini";
    QSettings settings(configPath, QSettings::IniFormat);
    for (auto& col : m_columns) {
        col->loadConfig(settings);
    }
}
void GalleryColumnManager::saveAllConfigs() const {
    QString configPath = QCoreApplication::applicationDirPath() + "/AudioFFT_Config.ini";
    QSettings settings(configPath, QSettings::IniFormat);
    for (const auto& col : m_columns) {
        col->saveConfig(settings);
    }
    settings.sync();
}