#include "GalleryColumnBitrate.h"
#include "GalleryColumnManager.h"
#include <QWidgetAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <cmath>
#include <algorithm>
GalleryColumnBitrate::GalleryColumnBitrate() {}
GalleryColumnType GalleryColumnBitrate::type() const { return GalleryColumnType::Bitrate; }
QString GalleryColumnBitrate::headerText() const { return QObject::tr("码率"); }
int GalleryColumnBitrate::defaultAlignment() const { return Qt::AlignRight | Qt::AlignVCenter; }
bool GalleryColumnBitrate::hasConfigMenu() const { return true; }
QString GalleryColumnBitrate::formatDisplay(const GalleryItemData& item) const {
    if (item.isDirectory || item.bitrate <= 0.0) return QString();
    return formatBitrateNumber(item.bitrate);
}
QString GalleryColumnBitrate::formatBitrateNumber(double bps) const {
    if (bps < 0.0) return QString();
    double val = bps;
    if (m_timeUnit == TimeUnit::Minute) {
        val *= 60.0;
    } else if (m_timeUnit == TimeUnit::Hour) {
        val *= 3600.0;
    }
    if (m_unit == Unit::Byte) {
        val /= 8.0;
    }
    double divisor = (m_radix == Radix::Base1024) ? 1024.0 : 1000.0;
    int prefixLevel = 0;
    if (m_prefix == Prefix::Auto) {
        while (val >= divisor && prefixLevel < 4) {
            val /= divisor;
            prefixLevel++;
        }
    } else {
        prefixLevel = static_cast<int>(m_prefix) - 1;
        if (prefixLevel < 0) prefixLevel = 0;
        for (int i = 0; i < prefixLevel; ++i) {
            val /= divisor;
        }
    }
    if (m_decimals == 0 && prefixLevel > 0) {
        val = std::round(val);
    }
    QString numStr = QString::number(val, 'f', m_decimals);
    int dotIdx = numStr.indexOf('.');
    QString intPart = (dotIdx == -1) ? numStr : numStr.left(dotIdx);
    QString fracPart = (dotIdx == -1) ? "" : numStr.mid(dotIdx + 1);
    QChar sepChar;
    if (m_groupSeparator == GroupSeparator::Space) sepChar = ' ';
    else if (m_groupSeparator == GroupSeparator::Comma) sepChar = ',';
    else if (m_groupSeparator == GroupSeparator::Dot) sepChar = '.';
    else if (m_groupSeparator == GroupSeparator::Apostrophe) sepChar = '\'';
    if (m_grouping != Grouping::None) {
        int step = (m_grouping == Grouping::Three) ? 3 : 4;
        for (int i = intPart.length() - step; i > 0; i -= step) {
            intPart.insert(i, sepChar);
        }
    }
    QString result = intPart;
    if (!fracPart.isEmpty()) {
        QChar decChar = (m_decimalPoint == DecimalPoint::Dot) ? '.' : ',';
        result += decChar + fracPart;
    }
    QString suffix;
    if (prefixLevel == 1) suffix = (m_radix == Radix::Base1000) ? "k" : "K";
    else if (prefixLevel == 2) suffix = "M";
    else if (prefixLevel == 3) suffix = "G";
    else if (prefixLevel == 4) suffix = "T";
    if (!suffix.isEmpty() && m_radix == Radix::Base1024) {
        suffix += "i";
    }
    suffix += (m_unit == Unit::Byte) ? "B" : "b";
    suffix += (m_fractionLine == FractionLine::P) ? "p" : "/";
    if (m_timeUnit == TimeUnit::Second) suffix += "s";
    else if (m_timeUnit == TimeUnit::Minute) suffix += "m";
    else if (m_timeUnit == TimeUnit::Hour) suffix += "h";
    return result + " " + suffix;
}
QMenu* GalleryColumnBitrate::createConfigMenu(QWidget* parent) {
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
    )");
    QWidgetAction* action = new QWidgetAction(menu);
    QWidget* container = new QWidget();
    QGridLayout* layout = new QGridLayout(container);
    layout->setContentsMargins(5, 5, 5, 5);
    layout->setVerticalSpacing(5);
    layout->setHorizontalSpacing(4);
    auto onConfigChanged = [this]() {
        GalleryColumnManager::instance().notifyFormatChanged(type());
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
    QLabel* lblUnit = nullptr; QWidget* wUnit = nullptr;
    QList<QPushButton*> btnUnit; QList<Unit> valUnit;
    createGroup(0, QObject::tr("单位:"), QList<QPair<QString, Unit>>{
        {"B", Unit::Byte},
        {"b", Unit::Bit}
    }, m_unit, btnUnit, valUnit, lblUnit, wUnit);
    QLabel* lblPrefix = nullptr; QWidget* wPrefix = nullptr;
    QList<QPushButton*> btnPrefix; QList<Prefix> valPrefix;
    createGroup(1, QObject::tr("进位:"), QList<QPair<QString, Prefix>>{
        {"K", Prefix::K},
        {"M", Prefix::M},
        {"G", Prefix::G},
        {"T", Prefix::T},
        {QObject::tr("无"), Prefix::None},
        {QObject::tr("自动"), Prefix::Auto}
    }, m_prefix, btnPrefix, valPrefix, lblPrefix, wPrefix);
    QLabel* lblRadix = nullptr; QWidget* wRadix = nullptr;
    QList<QPushButton*> btnRadix; QList<Radix> valRadix;
    createGroup(2, QObject::tr("进制:"), QList<QPair<QString, Radix>>{
        {"1024", Radix::Base1024},
        {"1000", Radix::Base1000}
    }, m_radix, btnRadix, valRadix, lblRadix, wRadix);
    QLabel* lblGrouping = nullptr; QWidget* wGrouping = nullptr;
    QList<QPushButton*> btnGrouping; QList<Grouping> valGrouping;
    createGroup(3, QObject::tr("分组:"), QList<QPair<QString, Grouping>>{
        {"3", Grouping::Three},
        {"4", Grouping::Four},
        {QObject::tr("无"), Grouping::None}
    }, m_grouping, btnGrouping, valGrouping, lblGrouping, wGrouping);
    if (m_groupSeparator != GroupSeparator::Space && m_groupSeparator != GroupSeparator::Comma &&
        m_groupSeparator != GroupSeparator::Dot && m_groupSeparator != GroupSeparator::Apostrophe) {
        m_groupSeparator = GroupSeparator::Comma;
    }
    QLabel* lblSeparator = nullptr; QWidget* wSeparator = nullptr;
    QList<QPushButton*> btnSeparator; QList<GroupSeparator> valSeparator;
    createGroup(4, QObject::tr("分隔符:"), QList<QPair<QString, GroupSeparator>>{
        {",", GroupSeparator::Comma},
        {".", GroupSeparator::Dot},
        {" ", GroupSeparator::Space},
        {"'", GroupSeparator::Apostrophe}
    }, m_groupSeparator, btnSeparator, valSeparator, lblSeparator, wSeparator);
    QLabel* lblDecimal = nullptr; QWidget* wDecimal = nullptr;
    QList<QPushButton*> btnDecimal; QList<DecimalPoint> valDecimal;
    createGroup(5, QObject::tr("小数点:"), QList<QPair<QString, DecimalPoint>>{
        {",", DecimalPoint::Comma},
        {".", DecimalPoint::Dot}
    }, m_decimalPoint, btnDecimal, valDecimal, lblDecimal, wDecimal);
    QLabel* lblDecimals = new QLabel(QObject::tr("小数位数:"));
    layout->addWidget(lblDecimals, 6, 0, Qt::AlignRight | Qt::AlignVCenter);
    QWidget* wDecimals = new QWidget();
    QHBoxLayout* lDecimals = new QHBoxLayout(wDecimals);
    lDecimals->setContentsMargins(0, 0, 5, 0);
    lDecimals->setSpacing(0);
    QSlider* sliderDecimals = new QSlider(Qt::Horizontal);
    sliderDecimals->setRange(0, 9);
    sliderDecimals->setValue(m_decimals);
    QLabel* lblDecimalsVal = new QLabel(QString::number(m_decimals));
    lblDecimalsVal->setFixedWidth(25);
    lblDecimalsVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    lDecimals->addWidget(sliderDecimals);
    lDecimals->addWidget(lblDecimalsVal);
    layout->addWidget(wDecimals, 6, 1, Qt::AlignVCenter);
    QLabel* lblFraction = nullptr; QWidget* wFraction = nullptr;
    QList<QPushButton*> btnFraction; QList<FractionLine> valFraction;
    createGroup(7, QObject::tr("分数线:"), QList<QPair<QString, FractionLine>>{
        {"p", FractionLine::P},
        {"/", FractionLine::Slash}
    }, m_fractionLine, btnFraction, valFraction, lblFraction, wFraction);
    QLabel* lblTime = nullptr; QWidget* wTime = nullptr;
    QList<QPushButton*> btnTime; QList<TimeUnit> valTime;
    createGroup(8, QObject::tr("时间单位:"), QList<QPair<QString, TimeUnit>>{
        {"s", TimeUnit::Second},
        {"m", TimeUnit::Minute},
        {"h", TimeUnit::Hour}
    }, m_timeUnit, btnTime, valTime, lblTime, wTime);
    auto updateSeparatorState = [=]() {
        bool enabled = (m_grouping != Grouping::None);
        lblSeparator->setEnabled(enabled);
        wSeparator->setEnabled(enabled);
    };
    updateSeparatorState();
    auto setButtonActive = [](QList<QPushButton*> buttonsList, auto valuesList, auto val) {
        for (int i = 0; i < buttonsList.size(); ++i) {
            buttonsList[i]->blockSignals(true);
            buttonsList[i]->setChecked(valuesList[i] == val);
            buttonsList[i]->blockSignals(false);
        }
    };
    auto resolveConflict = [this]() {
        bool conflict = false;
        if (m_decimalPoint == DecimalPoint::Dot && m_groupSeparator == GroupSeparator::Dot) conflict = true;
        if (m_decimalPoint == DecimalPoint::Comma && m_groupSeparator == GroupSeparator::Comma) conflict = true;
        return conflict;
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
    connectGroup(btnUnit, valUnit, [this](Unit v){ m_unit = v; }, [](){});
    connectGroup(btnPrefix, valPrefix, [this](Prefix v){ m_prefix = v; }, [](){});
    connectGroup(btnRadix, valRadix, [this](Radix v){ m_radix = v; }, [](){});
    connectGroup(btnGrouping, valGrouping, [this](Grouping v){ m_grouping = v; }, [=]() {
        updateSeparatorState();
    });
    connectGroup(btnSeparator, valSeparator, [this](GroupSeparator v){ m_groupSeparator = v; }, [=]() {
        if (resolveConflict()) {
            m_decimalPoint = (m_groupSeparator == GroupSeparator::Dot) ? DecimalPoint::Comma : DecimalPoint::Dot;
            setButtonActive(btnDecimal, valDecimal, m_decimalPoint);
        }
    });
    connectGroup(btnDecimal, valDecimal, [this](DecimalPoint v){ m_decimalPoint = v; }, [=]() {
        if (resolveConflict()) {
            m_groupSeparator = (m_decimalPoint == DecimalPoint::Dot) ? GroupSeparator::Comma : GroupSeparator::Dot;
            setButtonActive(btnSeparator, valSeparator, m_groupSeparator);
        }
    });
    connectGroup(btnFraction, valFraction, [this](FractionLine v){ m_fractionLine = v; }, [](){});
    connectGroup(btnTime, valTime, [this](TimeUnit v){ m_timeUnit = v; }, [](){});
    QObject::connect(sliderDecimals, &QSlider::valueChanged, [this, lblDecimalsVal, onConfigChanged](int val) {
        m_decimals = val;
        lblDecimalsVal->setNum(val);
        onConfigChanged();
    });
    action->setDefaultWidget(container);
    menu->addAction(action);
    return menu;
}
void GalleryColumnBitrate::loadConfig(QSettings& settings) {
    settings.beginGroup("GalleryColumn_Bitrate");
    m_radix = static_cast<Radix>(settings.value("Radix", static_cast<int>(Radix::Base1000)).toInt());
    m_unit = static_cast<Unit>(settings.value("Unit", static_cast<int>(Unit::Bit)).toInt());
    m_prefix = static_cast<Prefix>(settings.value("Prefix", static_cast<int>(Prefix::K)).toInt());
    m_grouping = static_cast<Grouping>(settings.value("Grouping", static_cast<int>(Grouping::Three)).toInt());
    m_decimalPoint = static_cast<DecimalPoint>(settings.value("DecimalPoint", static_cast<int>(DecimalPoint::Dot)).toInt());
    int sepVal = settings.value("GroupSeparator", static_cast<int>(GroupSeparator::Comma)).toInt();
    if (sepVal == 0) m_groupSeparator = GroupSeparator::Comma;
    else m_groupSeparator = static_cast<GroupSeparator>(sepVal);
    m_decimals = settings.value("Decimals", 0).toInt();
    m_fractionLine = static_cast<FractionLine>(settings.value("FractionLine", static_cast<int>(FractionLine::P)).toInt());
    m_timeUnit = static_cast<TimeUnit>(settings.value("TimeUnit", static_cast<int>(TimeUnit::Second)).toInt());
    settings.endGroup();
}
void GalleryColumnBitrate::saveConfig(QSettings& settings) const {
    settings.beginGroup("GalleryColumn_Bitrate");
    settings.setValue("Radix", static_cast<int>(m_radix));
    settings.setValue("Unit", static_cast<int>(m_unit));
    settings.setValue("Prefix", static_cast<int>(m_prefix));
    settings.setValue("Grouping", static_cast<int>(m_grouping));
    settings.setValue("DecimalPoint", static_cast<int>(m_decimalPoint));
    settings.setValue("GroupSeparator", static_cast<int>(m_groupSeparator));
    settings.setValue("Decimals", m_decimals);
    settings.setValue("FractionLine", static_cast<int>(m_fractionLine));
    settings.setValue("TimeUnit", static_cast<int>(m_timeUnit));
    settings.endGroup();
}