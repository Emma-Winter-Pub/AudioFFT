#pragma once
#include "XGalleryColumn.h"
class GalleryColumnSize : public XGalleryColumn {
public:
    GalleryColumnSize();
    ~GalleryColumnSize() override = default;
    GalleryColumnType type() const override;
    QString headerText() const override;
    int defaultAlignment() const override;
    bool hasConfigMenu() const override;
    QMenu* createConfigMenu(QWidget* parent) override;
    QString formatDisplay(const GalleryItemData& item) const override;
    void loadConfig(QSettings& settings) override;
    void saveConfig(QSettings& settings) const override;
private:
    enum class Radix { Base1024, Base1000 };
    enum class Unit { Byte, Bit };
    enum class Grouping { None, Three, Four };
    enum class Prefix { Auto, None, K, M, G, T };
    enum class DecimalPoint { Dot, Comma };
    enum class GroupSeparator { Space = 1, Comma = 2, Dot = 3, Apostrophe = 4 };
    Radix m_radix = Radix::Base1024;
    Unit m_unit = Unit::Byte;
    Grouping m_grouping = Grouping::Three;
    Prefix m_prefix = Prefix::Auto;
    DecimalPoint m_decimalPoint = DecimalPoint::Dot;
    GroupSeparator m_groupSeparator = GroupSeparator::Comma;
    int m_decimals = 2;
    QString formatSizeNumber(qint64 bytes) const;
};