#pragma once
#include "XGalleryColumn.h"
class GalleryColumnSampleRate : public XGalleryColumn {
public:
    GalleryColumnSampleRate();
    ~GalleryColumnSampleRate() override = default;
    GalleryColumnType type() const override;
    QString headerText() const override;
    int defaultAlignment() const override;
    bool hasConfigMenu() const override;
    QMenu* createConfigMenu(QWidget* parent) override;
    QString formatDisplay(const GalleryItemData& item) const override;
    void loadConfig(QSettings& settings) override;
    void saveConfig(QSettings& settings) const override;
private:
    enum class Unit { Hz, None };
    enum class Prefix { Auto, None, k, K, M, G };
    enum class Grouping { None, Three, Four };
    enum class DecimalPoint { Dot, Comma };
    enum class GroupSeparator { Space = 1, Comma = 2, Dot = 3, Apostrophe = 4 };
    Unit m_unit = Unit::Hz;
    Prefix m_prefix = Prefix::Auto;
    Grouping m_grouping = Grouping::Three;
    DecimalPoint m_decimalPoint = DecimalPoint::Dot;
    GroupSeparator m_groupSeparator = GroupSeparator::Comma;
    int m_decimals = 1;
    QString formatSampleRate(qint64 hz) const;
};