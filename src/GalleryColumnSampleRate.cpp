#include "GalleryColumnSampleRate.h"
#include "GalleryColumnManager.h"
#include <QWidgetAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
GalleryColumnSampleRate::GalleryColumnSampleRate() {}
GalleryColumnType GalleryColumnSampleRate::type() const { return GalleryColumnType::SampleRate; }
QString GalleryColumnSampleRate::headerText() const { return QObject::tr("采样率"); }
int GalleryColumnSampleRate::defaultAlignment() const { return Qt::AlignRight | Qt::AlignVCenter; }
bool GalleryColumnSampleRate::hasConfigMenu() const { return true; }
QString GalleryColumnSampleRate::formatDisplay(const GalleryItemData& item) const {
    if (item.isDirectory || item.sampleRate <= 0) return QString();
    return formatSampleRate(item.sampleRate);
}
QString GalleryColumnSampleRate::formatSampleRate(qint64 hz) const {
    if (hz < 0) return QString();
    double val = static_cast<double>(hz);
    int prefixLevel = 0;
    if (m_prefix == Prefix::Auto) {
        while (val >= 1000.0 && prefixLevel < 3) {
            val /= 1000.0;
            prefixLevel++;
        }
    } else {
        if (m_prefix == Prefix::k || m_prefix == Prefix::K) prefixLevel = 1;
        else if (m_prefix == Prefix::M) prefixLevel = 2;
        else if (m_prefix == Prefix::G) prefixLevel = 3;
        else prefixLevel = 0;
        for (int i = 0; i < prefixLevel; ++i) {
            val /= 1000.0;
        }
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
    QString pStr;
    if (m_prefix == Prefix::Auto) {
        if (prefixLevel == 1) pStr = "k";
        else if (prefixLevel == 2) pStr = "M";
        else if (prefixLevel == 3) pStr = "G";
    } else {
        if (m_prefix == Prefix::k) pStr = "k";
        else if (m_prefix == Prefix::K) pStr = "K";
        else if (m_prefix == Prefix::M) pStr = "M";
        else if (m_prefix == Prefix::G) pStr = "G";
    }
    QString uStr = (m_unit == Unit::Hz) ? "Hz" : "";
    QString suffix = pStr + uStr;
    if (!suffix.isEmpty()) {
        result += " " + suffix;
    }
    return result;
}
QMenu* GalleryColumnSampleRate::createConfigMenu(QWidget* parent) {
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
    layout->setHorizontalSpacing(4);
    mainVLayout->addLayout(layout);
    auto refreshPreview = [this, lblPreview]() {
        lblPreview->setText(formatSampleRate(44100));
    };
    auto onConfigChanged = [this, refreshPreview]() {
        refreshPreview();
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
        {"Hz", Unit::Hz},
        {QObject::tr("无"), Unit::None}
    }, m_unit, btnUnit, valUnit, lblUnit, wUnit);
    QLabel* lblPrefix = nullptr; QWidget* wPrefix = nullptr;
    QList<QPushButton*> btnPrefix; QList<Prefix> valPrefix;
    createGroup(1, QObject::tr("进位:"), QList<QPair<QString, Prefix>>{
        {"k", Prefix::k},
        {"K", Prefix::K},
        {"M", Prefix::M},
        {"G", Prefix::G},
        {QObject::tr("无"), Prefix::None},
        {QObject::tr("自动"), Prefix::Auto}
    }, m_prefix, btnPrefix, valPrefix, lblPrefix, wPrefix);
    QLabel* lblGrouping = nullptr; QWidget* wGrouping = nullptr;
    QList<QPushButton*> btnGrouping; QList<Grouping> valGrouping;
    createGroup(2, QObject::tr("分组:"), QList<QPair<QString, Grouping>>{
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
    createGroup(3, QObject::tr("分隔符:"), QList<QPair<QString, GroupSeparator>>{
        {",", GroupSeparator::Comma},
        {".", GroupSeparator::Dot},
        {" ", GroupSeparator::Space},
        {"'", GroupSeparator::Apostrophe}
    }, m_groupSeparator, btnSeparator, valSeparator, lblSeparator, wSeparator);
    QLabel* lblDecimal = nullptr; QWidget* wDecimal = nullptr;
    QList<QPushButton*> btnDecimal; QList<DecimalPoint> valDecimal;
    createGroup(4, QObject::tr("小数点:"), QList<QPair<QString, DecimalPoint>>{
        {",", DecimalPoint::Comma},
        {".", DecimalPoint::Dot}
    }, m_decimalPoint, btnDecimal, valDecimal, lblDecimal, wDecimal);
    QLabel* lblDecimals = new QLabel(QObject::tr("小数位数:"));
    layout->addWidget(lblDecimals, 5, 0, Qt::AlignRight | Qt::AlignVCenter);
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
    layout->addWidget(wDecimals, 5, 1, Qt::AlignVCenter);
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
    QObject::connect(sliderDecimals, &QSlider::valueChanged, [this, lblDecimalsVal, onConfigChanged](int val) {
        m_decimals = val;
        lblDecimalsVal->setNum(val);
        onConfigChanged();
    });
    refreshPreview();
    action->setDefaultWidget(container);
    menu->addAction(action);
    return menu;
}
void GalleryColumnSampleRate::loadConfig(QSettings& settings) {
    settings.beginGroup("GalleryColumn_SampleRate");
    m_unit = static_cast<Unit>(settings.value("Unit", static_cast<int>(Unit::Hz)).toInt());
    m_prefix = static_cast<Prefix>(settings.value("Prefix", static_cast<int>(Prefix::Auto)).toInt());
    m_grouping = static_cast<Grouping>(settings.value("Grouping", static_cast<int>(Grouping::Three)).toInt());
    m_decimalPoint = static_cast<DecimalPoint>(settings.value("DecimalPoint", static_cast<int>(DecimalPoint::Dot)).toInt());
    int sepVal = settings.value("GroupSeparator", static_cast<int>(GroupSeparator::Comma)).toInt();
    if (sepVal == 0) m_groupSeparator = GroupSeparator::Comma;
    else m_groupSeparator = static_cast<GroupSeparator>(sepVal);
    m_decimals = settings.value("Decimals", 1).toInt();
    settings.endGroup();
}
void GalleryColumnSampleRate::saveConfig(QSettings& settings) const {
    settings.beginGroup("GalleryColumn_SampleRate");
    settings.setValue("Unit", static_cast<int>(m_unit));
    settings.setValue("Prefix", static_cast<int>(m_prefix));
    settings.setValue("Grouping", static_cast<int>(m_grouping));
    settings.setValue("DecimalPoint", static_cast<int>(m_decimalPoint));
    settings.setValue("GroupSeparator", static_cast<int>(m_groupSeparator));
    settings.setValue("Decimals", m_decimals);
    settings.endGroup();
}