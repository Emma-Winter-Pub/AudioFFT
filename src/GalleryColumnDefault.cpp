#include "GalleryColumnDefault.h"
GalleryColumnDefault::GalleryColumnDefault(GalleryColumnType type, const QString& headerText, int alignment, DisplayExtractor extractor)
    : m_type(type), m_headerText(headerText), m_alignment(alignment), m_extractor(std::move(extractor))
{
}
GalleryColumnType GalleryColumnDefault::type() const { return m_type; }
QString GalleryColumnDefault::headerText() const { return m_headerText; }
int GalleryColumnDefault::defaultAlignment() const { return m_alignment; }
bool GalleryColumnDefault::hasConfigMenu() const {
    return false;
}
QMenu* GalleryColumnDefault::createConfigMenu(QWidget* parent) {
    Q_UNUSED(parent);
    return nullptr;
}
QString GalleryColumnDefault::formatDisplay(const GalleryItemData& item) const {
    if (m_extractor) {
        return m_extractor(item);
    }
    return QString();
}
void GalleryColumnDefault::loadConfig(QSettings& settings) {
    Q_UNUSED(settings);
}
void GalleryColumnDefault::saveConfig(QSettings& settings) const {
    Q_UNUSED(settings);
}