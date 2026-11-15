#include "GalleryColumnDateTime.h"
#include "GalleryColumnManager.h"
#include <QWidgetAction>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QFrame>
#include <QDateTime>
#include <algorithm>
GalleryColumnDateTime::DateFormat GalleryColumnDateTime::s_dateFormat = GalleryColumnDateTime::DateFormat::YMD;
GalleryColumnDateTime::DateSeparator GalleryColumnDateTime::s_dateSeparator = GalleryColumnDateTime::DateSeparator::Slash;
GalleryColumnDateTime::DateTextFormat GalleryColumnDateTime::s_dateTextFormat = GalleryColumnDateTime::DateTextFormat::Chinese;
bool GalleryColumnDateTime::s_datePadding = true;
bool GalleryColumnDateTime::s_timeEnabled = true;
GalleryColumnDateTime::TimeFormat GalleryColumnDateTime::s_timeFormat = GalleryColumnDateTime::TimeFormat::HHmm;
GalleryColumnDateTime::TimeSeparator GalleryColumnDateTime::s_timeSeparator = GalleryColumnDateTime::TimeSeparator::Colon;
GalleryColumnDateTime::TimeTextFormat GalleryColumnDateTime::s_timeTextFormat = GalleryColumnDateTime::TimeTextFormat::Chinese;
GalleryColumnDateTime::TimeSystem GalleryColumnDateTime::s_timeSystem = GalleryColumnDateTime::TimeSystem::Hour24;
GalleryColumnDateTime::Hour12Marker GalleryColumnDateTime::s_hour12Marker = GalleryColumnDateTime::Hour12Marker::Chinese;
bool GalleryColumnDateTime::s_timePadding = true;
GalleryColumnDateTime::GalleryColumnDateTime(GalleryColumnType type, const QString& headerText)
    : m_type(type), m_headerText(headerText)
{
}
GalleryColumnType GalleryColumnDateTime::type() const { return m_type; }
QString GalleryColumnDateTime::headerText() const { return m_headerText; }
int GalleryColumnDateTime::defaultAlignment() const { return Qt::AlignLeft | Qt::AlignVCenter; }
bool GalleryColumnDateTime::hasConfigMenu() const { return true; }
QString GalleryColumnDateTime::formatDisplay(const GalleryItemData& item) const {
    qint64 msecs = 0;
    if (m_type == GalleryColumnType::DateModified) {
        if (!item.isDateValid || item.lastModifiedMsecs <= 0) return QStringLiteral("--");
        msecs = item.lastModifiedMsecs;
    } else if (m_type == GalleryColumnType::DateCreated) {
        if (!item.isCreatedDateValid || item.createdMsecs <= 0) return QStringLiteral("--");
        msecs = item.createdMsecs;
    } else {
        return QString();
    }
    return formatDateTime(QDateTime::fromMSecsSinceEpoch(msecs));
}
QString GalleryColumnDateTime::formatDateTime(const QDateTime& dt) {
    if (!dt.isValid()) {
        return QStringLiteral("--");
    }
    const QDate date = dt.date();
    const QTime time = dt.time();
    auto padNumber = [](int v, bool pad) {
        return pad ? QString::number(v).rightJustified(2, QChar('0')) : QString::number(v);
    };
    auto padFixed2 = [](int v) {
        return QString::number(v).rightJustified(2, QChar('0'));
    };
    const QString yearStr = QString::number(date.year());
    QString monthStr, dayStr;
    if (s_dateSeparator == DateSeparator::Text && s_dateTextFormat == DateTextFormat::EnglishMonth) {
        static const char* const engMonths[] = {
            "Jan", "Feb", "Mar", "Apr", "May", "Jun",
            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
        };
        monthStr = QString::fromLatin1(engMonths[std::clamp(date.month(), 1, 12) - 1]);
        dayStr   = padNumber(date.day(), s_datePadding);
    } else {
        monthStr = padNumber(date.month(), s_datePadding);
        dayStr   = padNumber(date.day(), s_datePadding);
    }
    QString dateStr;
    if (s_dateSeparator == DateSeparator::Text) {
        if (s_dateTextFormat == DateTextFormat::Chinese) {
            switch (s_dateFormat) {
                case DateFormat::YMD: dateStr = yearStr + QStringLiteral("年") + monthStr + QStringLiteral("月") + dayStr + QStringLiteral("日"); break;
                case DateFormat::DMY: dateStr = dayStr + QStringLiteral("日") + monthStr + QStringLiteral("月") + yearStr + QStringLiteral("年"); break;
                case DateFormat::MDY: dateStr = monthStr + QStringLiteral("月") + dayStr + QStringLiteral("日") + yearStr + QStringLiteral("年"); break;
            }
        } else {
            switch (s_dateFormat) {
                case DateFormat::YMD: dateStr = yearStr + ' ' + monthStr + ' ' + dayStr; break;
                case DateFormat::DMY: dateStr = dayStr + ' ' + monthStr + ' ' + yearStr; break;
                case DateFormat::MDY: dateStr = monthStr + ' ' + dayStr + ' ' + yearStr; break;
            }
        }
    } else {
        QChar sep = '/';
        if (s_dateSeparator == DateSeparator::Dash)       sep = '-';
        else if (s_dateSeparator == DateSeparator::Dot)   sep = '.';
        else if (s_dateSeparator == DateSeparator::Space) sep = ' ';
        switch (s_dateFormat) {
            case DateFormat::YMD: dateStr = yearStr + sep + monthStr + sep + dayStr; break;
            case DateFormat::DMY: dateStr = dayStr + sep + monthStr + sep + yearStr; break;
            case DateFormat::MDY: dateStr = monthStr + sep + dayStr + sep + yearStr; break;
        }
    }
    if (!s_timeEnabled) { return dateStr; }
    const int hour24 = time.hour();
    int displayHour = hour24;
    QString markerStr;
    bool markerIsPrefix = false;
    if (s_timeSystem == TimeSystem::Hour12) {
        const bool isPM = (hour24 >= 12);
        displayHour = (hour24 % 12 == 0) ? 12 : (hour24 % 12);
        switch (s_hour12Marker) {
            case Hour12Marker::Chinese:
                markerStr = isPM ? QStringLiteral("下午") : QStringLiteral("上午");
                markerIsPrefix = true;
                break;
            case Hour12Marker::UpperCase:
                markerStr = isPM ? QStringLiteral("PM") : QStringLiteral("AM");
                break;
            case Hour12Marker::LowerCase:
                markerStr = isPM ? QStringLiteral("pm") : QStringLiteral("am");
                break;
        }
    }
    const QString hourStr   = padNumber(displayHour, s_timePadding);
    const QString minuteStr = padFixed2(time.minute());
    const QString secondStr = padFixed2(time.second());
    const bool withSeconds  = (s_timeFormat == TimeFormat::HHmmss);
    QString rawTimeStr;
    if (s_timeSeparator == TimeSeparator::Text) {
        const QString uH = (s_timeTextFormat == TimeTextFormat::Chinese) ? QStringLiteral("时") : QStringLiteral("h");
        const QString uM = (s_timeTextFormat == TimeTextFormat::Chinese) ? QStringLiteral("分") : QStringLiteral("m");
        const QString uS = (s_timeTextFormat == TimeTextFormat::Chinese) ? QStringLiteral("秒") : QStringLiteral("s");
        rawTimeStr = withSeconds ? (hourStr + uH + minuteStr + uM + secondStr + uS)
                                 : (hourStr + uH + minuteStr + uM);
    } else {
        QChar sep = ':';
        if (s_timeSeparator == TimeSeparator::Dot)        sep = '.';
        else if (s_timeSeparator == TimeSeparator::Space) sep = ' ';
        rawTimeStr = withSeconds ? (hourStr + sep + minuteStr + sep + secondStr)
                                 : (hourStr + sep + minuteStr);
    }
    QString timeStr = rawTimeStr;
    if (s_timeSystem == TimeSystem::Hour12 && !markerStr.isEmpty()) {
        timeStr = markerIsPrefix ? (markerStr + ' ' + rawTimeStr) : (rawTimeStr + ' ' + markerStr);
    }
    return dateStr + ' ' + timeStr;
}
QMenu* GalleryColumnDateTime::createConfigMenu(QWidget* parent) {
    QMenu* menu = new QMenu(parent);
    menu->setStyleSheet(R"(
        QMenu { background-color: #3B4453; border: 1px solid #1C222B; }
        QLabel { color: #E0E0E0; font-size: 12px; }
        QLabel:disabled { color: #666666; }
        QPushButton {
            background-color: transparent;
            color: #D9D9D9;
            border: 1px solid #5A687A;
            padding: 2px 8px;
            font-size: 12px;
            border-radius: 0px;
            outline: none;
        }
        QPushButton:hover {
            background-color: #4E5A6E;
            color: white;
            border: 1px solid #4E5A6E;
        }
        QPushButton:pressed {
            background-color: #2B333E;
            border: 1px solid #2B333E;
        }
        QPushButton:checked {
            background-color: #4A90E2;
            color: white;
            border: 1px solid #4A90E2;
        }
        QPushButton:disabled {
            background-color: transparent;
            color: #555555;
            border: 1px solid #3A4250;
        }
        QPushButton:disabled:checked {
            background-color: #2A4365;
            color: #7A90A8;
            border: 1px solid #2A4365;
        }
        QCheckBox {
            color: #E0E0E0;
            font-size: 12px;
        }
        QCheckBox:disabled {
            color: #666666;
        }
        QFrame[frameShape="4"] {
            color: #2B333E;
            background-color: #2B333E;
            border: none;
            max-height: 1px;
            min-height: 1px;
        }
    )");
    QWidgetAction* action = new QWidgetAction(menu);
    QWidget* container = new QWidget();
    QVBoxLayout* mainVLayout = new QVBoxLayout(container);
    mainVLayout->setContentsMargins(6, 6, 6, 6);
    mainVLayout->setSpacing(6);
    QLabel* lblPreview = new QLabel();
    lblPreview->setStyleSheet("color: #4CC2FF; font-weight: bold; font-size: 12px; padding: 2px 0px;");
    lblPreview->setAlignment(Qt::AlignCenter);
    mainVLayout->addWidget(lblPreview);
    QFrame* previewSep = new QFrame();
    previewSep->setFrameShape(QFrame::HLine);
    previewSep->setFrameShadow(QFrame::Plain);
    mainVLayout->addWidget(previewSep);
    QGridLayout* layout = new QGridLayout();
    layout->setContentsMargins(0, 2, 0, 2);
    layout->setVerticalSpacing(5);
    layout->setHorizontalSpacing(6);
    mainVLayout->addLayout(layout);
    const QDateTime sampleDt(QDate(2001, 1, 2), QTime(2, 3, 4));
    auto refreshPreview = [lblPreview, sampleDt]() {
        lblPreview->setText(formatDateTime(sampleDt));
    };
    auto onConfigChanged = [refreshPreview]() {
        refreshPreview();
        GalleryColumnManager::instance().notifyFormatChanged(GalleryColumnType::DateModified);
        GalleryColumnManager::instance().notifyFormatChanged(GalleryColumnType::DateCreated);
        GalleryColumnManager::instance().saveAllConfigs();
    };
    auto createGroup = [&](int r, const QString& labelText, const auto& options, auto currentValue, auto& buttonsList, auto& valuesList, QLabel*& outLabel, QWidget*& outContainer) {
        outLabel = new QLabel(labelText);
        layout->addWidget(outLabel, r, 0, Qt::AlignRight | Qt::AlignVCenter);
        outContainer = new QWidget();
        QHBoxLayout* btnLayout = new QHBoxLayout(outContainer);
        btnLayout->setContentsMargins(0, 0, 0, 0);
        btnLayout->setSpacing(4);
        for (const auto& opt : options) {
            QPushButton* btn = new QPushButton(opt.first);
            btn->setCheckable(true);
            if (opt.second == currentValue) {
                btn->setChecked(true);
            }
            btnLayout->addWidget(btn);
            buttonsList.append(btn);
            valuesList.append(opt.second);
        }
        btnLayout->addStretch();
        layout->addWidget(outContainer, r, 1, Qt::AlignVCenter);
    };
    auto setButtonActive = [](QList<QPushButton*> buttonsList, auto valuesList, auto val) {
        for (int i = 0; i < buttonsList.size(); ++i) {
            buttonsList[i]->blockSignals(true);
            buttonsList[i]->setChecked(valuesList[i] == val);
            buttonsList[i]->blockSignals(false);
        }
    };
    auto connectGroup = [=](QList<QPushButton*> buttonsList, auto valuesList, auto setter, auto extraLogic) {
        for (int i = 0; i < buttonsList.size(); ++i) {
            QPushButton* btn = buttonsList[i];
            auto val = valuesList[i];
            QObject::connect(btn, &QPushButton::clicked, [=]() {
                setButtonActive(buttonsList, valuesList, val);
                setter(val);
                extraLogic();
                onConfigChanged();
            });
        }
    };
    int row = 0;
    QLabel* lblDateFormat = nullptr; QWidget* wDateFormat = nullptr;
    QList<QPushButton*> btnDateFormat; QList<DateFormat> valDateFormat;
    createGroup(row++, QObject::tr("格式:"), QList<QPair<QString, DateFormat>>{
        {QObject::tr("年月日"), DateFormat::YMD},
        {QObject::tr("日月年"), DateFormat::DMY},
        {QObject::tr("月日年"), DateFormat::MDY}
    }, s_dateFormat, btnDateFormat, valDateFormat, lblDateFormat, wDateFormat);
    QLabel* lblDateSep = nullptr; QWidget* wDateSep = nullptr;
    QList<QPushButton*> btnDateSep; QList<DateSeparator> valDateSep;
    createGroup(row++, QObject::tr("分隔符:"), QList<QPair<QString, DateSeparator>>{
        {QStringLiteral("/"), DateSeparator::Slash},
        {QStringLiteral("-"), DateSeparator::Dash},
        {QStringLiteral("."), DateSeparator::Dot},
        {QStringLiteral(" "), DateSeparator::Space},
        {QObject::tr("文字"), DateSeparator::Text}
    }, s_dateSeparator, btnDateSep, valDateSep, lblDateSep, wDateSep);
    QLabel* lblDateText = nullptr; QWidget* wDateText = nullptr;
    QList<QPushButton*> btnDateText; QList<DateTextFormat> valDateText;
    createGroup(row++, QObject::tr("文字:"), QList<QPair<QString, DateTextFormat>>{
        {QStringLiteral("年月日"), DateTextFormat::Chinese},
        {QStringLiteral("Y Month D"), DateTextFormat::EnglishMonth}
    }, s_dateTextFormat, btnDateText, valDateText, lblDateText, wDateText);
    QPushButton* btnChineseDate = nullptr;
    QPushButton* btnEnglishMonth = nullptr;
    for (int i = 0; i < valDateText.size(); ++i) {
        if (valDateText[i] == DateTextFormat::Chinese) btnChineseDate = btnDateText[i];
        else if (valDateText[i] == DateTextFormat::EnglishMonth) btnEnglishMonth = btnDateText[i];
    }
    auto updateDateTextLabels = [btnChineseDate, btnEnglishMonth]() {
        if (btnChineseDate) {
            switch (s_dateFormat) {
                case DateFormat::YMD: btnChineseDate->setText(QStringLiteral("年月日")); break;
                case DateFormat::DMY: btnChineseDate->setText(QStringLiteral("日月年")); break;
                case DateFormat::MDY: btnChineseDate->setText(QStringLiteral("月日年")); break;
            }
        }
        if (btnEnglishMonth) {
            switch (s_dateFormat) {
                case DateFormat::YMD: btnEnglishMonth->setText(QStringLiteral("Y Month D")); break;
                case DateFormat::DMY: btnEnglishMonth->setText(QStringLiteral("D Month Y")); break;
                case DateFormat::MDY: btnEnglishMonth->setText(QStringLiteral("Month D Y")); break;
            }
        }
    };
    updateDateTextLabels();
    auto updateDateTextState = [=]() {
        bool isText = (s_dateSeparator == DateSeparator::Text);
        lblDateText->setEnabled(isText);
        wDateText->setEnabled(isText);
        for (auto* b : btnDateText) b->setEnabled(isText);
    };
    updateDateTextState();
    QLabel* lblDatePadding = new QLabel(QObject::tr("补零:"));
    layout->addWidget(lblDatePadding, row, 0, Qt::AlignRight | Qt::AlignVCenter);
    QCheckBox* chkDatePadding = new QCheckBox(QObject::tr("启用"));
    chkDatePadding->setChecked(s_datePadding);
    layout->addWidget(chkDatePadding, row++, 1, Qt::AlignVCenter);
    QFrame* hLine = new QFrame();
    hLine->setFrameShape(QFrame::HLine);
    hLine->setFrameShadow(QFrame::Plain);
    layout->addWidget(hLine, row++, 0, 1, 2);
    QLabel* lblTimeSwitch = new QLabel(QObject::tr("时间:"));
    layout->addWidget(lblTimeSwitch, row, 0, Qt::AlignRight | Qt::AlignVCenter);
    QCheckBox* chkTimeEnabled = new QCheckBox(QObject::tr("启用"));
    chkTimeEnabled->setChecked(s_timeEnabled);
    layout->addWidget(chkTimeEnabled, row++, 1, Qt::AlignVCenter);
    QLabel* lblTimeFormat = nullptr; QWidget* wTimeFormat = nullptr;
    QList<QPushButton*> btnTimeFormat; QList<TimeFormat> valTimeFormat;
    createGroup(row++, QObject::tr("格式:"), QList<QPair<QString, TimeFormat>>{
        {QObject::tr("时分"), TimeFormat::HHmm},
        {QObject::tr("时分秒"), TimeFormat::HHmmss}
    }, s_timeFormat, btnTimeFormat, valTimeFormat, lblTimeFormat, wTimeFormat);
    QLabel* lblTimeSystem = nullptr; QWidget* wTimeSystem = nullptr;
    QList<QPushButton*> btnTimeSystem; QList<TimeSystem> valTimeSystem;
    createGroup(row++, QObject::tr("进制:"), QList<QPair<QString, TimeSystem>>{
        {QObject::tr("24小时"), TimeSystem::Hour24},
        {QObject::tr("12小时"), TimeSystem::Hour12}
    }, s_timeSystem, btnTimeSystem, valTimeSystem, lblTimeSystem, wTimeSystem);
    QLabel* lblHour12Marker = nullptr; QWidget* wHour12Marker = nullptr;
    QList<QPushButton*> btnHour12Marker; QList<Hour12Marker> valHour12Marker;
    createGroup(row++, QObject::tr("标识:"), QList<QPair<QString, Hour12Marker>>{
        {QStringLiteral("上午 下午"), Hour12Marker::Chinese},
        {QStringLiteral("AM PM"), Hour12Marker::UpperCase},
        {QStringLiteral("am pm"), Hour12Marker::LowerCase}
    }, s_hour12Marker, btnHour12Marker, valHour12Marker, lblHour12Marker, wHour12Marker);
    QLabel* lblTimeSep = nullptr; QWidget* wTimeSep = nullptr;
    QList<QPushButton*> btnTimeSep; QList<TimeSeparator> valTimeSep;
    createGroup(row++, QObject::tr("分隔符:"), QList<QPair<QString, TimeSeparator>>{
        {QStringLiteral(":"), TimeSeparator::Colon},
        {QStringLiteral("."), TimeSeparator::Dot},
        {QStringLiteral(" "), TimeSeparator::Space},
        {QObject::tr("文字"), TimeSeparator::Text}
    }, s_timeSeparator, btnTimeSep, valTimeSep, lblTimeSep, wTimeSep);
    QLabel* lblTimeText = nullptr; QWidget* wTimeText = nullptr;
    QList<QPushButton*> btnTimeText; QList<TimeTextFormat> valTimeText;
    createGroup(row++, QObject::tr("文字:"), QList<QPair<QString, TimeTextFormat>>{
        {QStringLiteral("时分"), TimeTextFormat::Chinese},
        {QStringLiteral("h"), TimeTextFormat::EuropeanH}
    }, s_timeTextFormat, btnTimeText, valTimeText, lblTimeText, wTimeText);
    QPushButton* btnChineseTime = nullptr;
    QPushButton* btnEuropeanH   = nullptr;
    for (int i = 0; i < valTimeText.size(); ++i) {
        if (valTimeText[i] == TimeTextFormat::Chinese) btnChineseTime = btnTimeText[i];
        else if (valTimeText[i] == TimeTextFormat::EuropeanH) btnEuropeanH = btnTimeText[i];
    }
    auto updateTimeTextLabels = [btnChineseTime, btnEuropeanH]() {
        const bool withSeconds = (s_timeFormat == TimeFormat::HHmmss);
        if (btnChineseTime) {
            btnChineseTime->setText(withSeconds ? QStringLiteral("时分秒") : QStringLiteral("时分"));
        }
        if (btnEuropeanH) {
            btnEuropeanH->setText(withSeconds ? QStringLiteral("hms") : QStringLiteral("hm"));
        }
    };
    updateTimeTextLabels();
    QLabel* lblTimePadding = new QLabel(QObject::tr("补零:"));
    layout->addWidget(lblTimePadding, row, 0, Qt::AlignRight | Qt::AlignVCenter);
    QCheckBox* chkTimePadding = new QCheckBox(QObject::tr("启用"));
    chkTimePadding->setChecked(s_timePadding);
    layout->addWidget(chkTimePadding, row++, 1, Qt::AlignVCenter);
    auto updateTimeDependencyState = [=]() {
        bool timeOn = s_timeEnabled;
        lblTimeFormat->setEnabled(timeOn);
        wTimeFormat->setEnabled(timeOn);
        for (auto* b : btnTimeFormat) b->setEnabled(timeOn);
        lblTimeSystem->setEnabled(timeOn);
        wTimeSystem->setEnabled(timeOn);
        for (auto* b : btnTimeSystem) b->setEnabled(timeOn);
        lblTimeSep->setEnabled(timeOn);
        wTimeSep->setEnabled(timeOn);
        for (auto* b : btnTimeSep) b->setEnabled(timeOn);
        lblTimePadding->setEnabled(timeOn);
        chkTimePadding->setEnabled(timeOn);
        bool markerOn = timeOn && (s_timeSystem == TimeSystem::Hour12);
        lblHour12Marker->setEnabled(markerOn);
        wHour12Marker->setEnabled(markerOn);
        for (auto* b : btnHour12Marker) b->setEnabled(markerOn);
        bool textOn = timeOn && (s_timeSeparator == TimeSeparator::Text);
        lblTimeText->setEnabled(textOn);
        wTimeText->setEnabled(textOn);
        for (auto* b : btnTimeText) b->setEnabled(textOn);
    };
    updateTimeDependencyState();
    connectGroup(btnDateFormat, valDateFormat, [updateDateTextLabels](DateFormat v) {
        s_dateFormat = v;
        updateDateTextLabels();
    }, [](){});
    connectGroup(btnDateSep, valDateSep, [updateDateTextState](DateSeparator v) {
        s_dateSeparator = v;
        updateDateTextState();
    }, [](){});
    connectGroup(btnDateText, valDateText, [](DateTextFormat v) {
        s_dateTextFormat = v;
    }, [](){});
    QObject::connect(chkDatePadding, &QCheckBox::toggled, [onConfigChanged](bool checked) {
        s_datePadding = checked;
        onConfigChanged();
    });
    QObject::connect(chkTimeEnabled, &QCheckBox::toggled, [updateTimeDependencyState, onConfigChanged](bool checked) {
        s_timeEnabled = checked;
        updateTimeDependencyState();
        onConfigChanged();
    });
    connectGroup(btnTimeFormat, valTimeFormat, [updateTimeTextLabels](TimeFormat v) {
        s_timeFormat = v;
        updateTimeTextLabels();
    }, [](){});
    connectGroup(btnTimeSystem, valTimeSystem, [updateTimeDependencyState](TimeSystem v) {
        s_timeSystem = v;
        updateTimeDependencyState();
    }, [](){});
    connectGroup(btnHour12Marker, valHour12Marker, [](Hour12Marker v) {
        s_hour12Marker = v;
    }, [](){});
    connectGroup(btnTimeSep, valTimeSep, [updateTimeDependencyState](TimeSeparator v) {
        s_timeSeparator = v;
        updateTimeDependencyState();
    }, [](){});
    connectGroup(btnTimeText, valTimeText, [](TimeTextFormat v) {
        s_timeTextFormat = v;
    }, [](){});
    QObject::connect(chkTimePadding, &QCheckBox::toggled, [onConfigChanged](bool checked) {
        s_timePadding = checked;
        onConfigChanged();
    });
    refreshPreview();
    action->setDefaultWidget(container);
    menu->addAction(action);
    return menu;
}
void GalleryColumnDateTime::loadConfig(QSettings& settings) {
    settings.beginGroup("GalleryColumn_DateTime");
    s_dateFormat     = static_cast<DateFormat>(settings.value("DateFormat", static_cast<int>(DateFormat::YMD)).toInt());
    s_dateSeparator  = static_cast<DateSeparator>(settings.value("DateSeparator", static_cast<int>(DateSeparator::Slash)).toInt());
    s_dateTextFormat = static_cast<DateTextFormat>(settings.value("DateTextFormat", static_cast<int>(DateTextFormat::Chinese)).toInt());
    s_datePadding    = settings.value("DatePadding", true).toBool();
    s_timeEnabled    = settings.value("TimeEnabled", true).toBool();
    s_timeFormat     = static_cast<TimeFormat>(settings.value("TimeFormat", static_cast<int>(TimeFormat::HHmm)).toInt());
    s_timeSeparator  = static_cast<TimeSeparator>(settings.value("TimeSeparator", static_cast<int>(TimeSeparator::Colon)).toInt());
    s_timeTextFormat = static_cast<TimeTextFormat>(settings.value("TimeTextFormat", static_cast<int>(TimeTextFormat::Chinese)).toInt());
    s_timeSystem     = static_cast<TimeSystem>(settings.value("TimeSystem", static_cast<int>(TimeSystem::Hour24)).toInt());
    s_hour12Marker   = static_cast<Hour12Marker>(settings.value("Hour12Marker", static_cast<int>(Hour12Marker::Chinese)).toInt());
    s_timePadding    = settings.value("TimePadding", true).toBool();
    settings.endGroup();
}
void GalleryColumnDateTime::saveConfig(QSettings& settings) const {
    settings.beginGroup("GalleryColumn_DateTime");
    settings.setValue("DateFormat", static_cast<int>(s_dateFormat));
    settings.setValue("DateSeparator", static_cast<int>(s_dateSeparator));
    settings.setValue("DateTextFormat", static_cast<int>(s_dateTextFormat));
    settings.setValue("DatePadding", s_datePadding);
    settings.setValue("TimeEnabled", s_timeEnabled);
    settings.setValue("TimeFormat", static_cast<int>(s_timeFormat));
    settings.setValue("TimeSeparator", static_cast<int>(s_timeSeparator));
    settings.setValue("TimeTextFormat", static_cast<int>(s_timeTextFormat));
    settings.setValue("TimeSystem", static_cast<int>(s_timeSystem));
    settings.setValue("Hour12Marker", static_cast<int>(s_hour12Marker));
    settings.setValue("TimePadding", s_timePadding);
    settings.endGroup();
}