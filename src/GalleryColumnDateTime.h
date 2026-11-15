#pragma once
#include "XGalleryColumn.h"
class GalleryColumnDateTime : public XGalleryColumn {
public:
    enum class DateFormat { YMD, DMY, MDY };
    enum class DateSeparator { Slash, Dash, Dot, Space, Text };
    enum class DateTextFormat { Chinese, EnglishMonth };
    enum class TimeFormat { HHmm, HHmmss };
    enum class TimeSeparator { Colon, Dot, Space, Text };
    enum class TimeTextFormat { Chinese, EuropeanH };
    enum class TimeSystem { Hour24, Hour12 };
    enum class Hour12Marker { Chinese, UpperCase, LowerCase };
    GalleryColumnDateTime(GalleryColumnType type, const QString& headerText);
    ~GalleryColumnDateTime() override = default;
    GalleryColumnType type() const override;
    QString headerText() const override;
    int defaultAlignment() const override;
    bool hasConfigMenu() const override;
    QMenu* createConfigMenu(QWidget* parent) override;
    QString formatDisplay(const GalleryItemData& item) const override;
    void loadConfig(QSettings& settings) override;
    void saveConfig(QSettings& settings) const override;
    static QString formatDateTime(const QDateTime& dt);
private:
    GalleryColumnType m_type;
    QString m_headerText;
    static DateFormat     s_dateFormat;
    static DateSeparator s_dateSeparator;
    static DateTextFormat s_dateTextFormat;
    static bool           s_datePadding;
    static bool           s_timeEnabled;
    static TimeFormat     s_timeFormat;
    static TimeSeparator s_timeSeparator;
    static TimeTextFormat s_timeTextFormat;
    static TimeSystem     s_timeSystem;
    static Hour12Marker   s_hour12Marker;
    static bool           s_timePadding;
};