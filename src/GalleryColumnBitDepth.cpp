#include "GalleryColumnBitDepth.h"
#include "GalleryColumnManager.h"
#include <QWidgetAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <algorithm>
#include <vector>
#include <cstdint>
namespace {
    QString calculatePowerOf2(int n) {
        if (n <= 0) {
            return {};
        }
        constexpr uint64_t BASE = 1'000'000'000'000'000'000ULL;
        std::vector<uint64_t> digits;
        digits.reserve(static_cast<size_t>(n / 60) + 2);
        digits.push_back(1);
        for (int i = 0; i < n; ++i) {
            uint64_t carry = 0;
            for (uint64_t& digit : digits) {
                const uint64_t value = digit * 2 + carry;
                digit = value % BASE;
                carry = value / BASE;
            }
            if (carry != 0) {
                digits.push_back(carry);
            }
        }
        QString result;
        result.reserve(static_cast<int>(n * 0.302 + 2));
        result.append(QString::number(digits.back()));
        for (int i = static_cast<int>(digits.size()) - 2; i >= 0; --i) {
            result.append(QString::number(digits[i]).rightJustified(18, QChar('0')));
        }
        return result;
    }
}
GalleryColumnBitDepth::GalleryColumnBitDepth() {}
GalleryColumnType GalleryColumnBitDepth::type() const { return GalleryColumnType::BitDepth; }
QString GalleryColumnBitDepth::headerText() const { return QObject::tr("位深"); }
int GalleryColumnBitDepth::defaultAlignment() const { return Qt::AlignRight | Qt::AlignVCenter; }
bool GalleryColumnBitDepth::hasConfigMenu() const { return true; }
QString GalleryColumnBitDepth::formatDisplay(const GalleryItemData& item) const {
    if (item.isDirectory || item.bitDepth <= 0) return QString();
    return formatBitDepthNumber(item.bitDepth);
}
QString GalleryColumnBitDepth::formatBitDepthNumber(int bitDepth) const {
    if (bitDepth <= 0) return QString();
    QString resultStr;
    if (m_base == BaseMode::Base2) {
        resultStr = QString::number(bitDepth);
    } else {
        resultStr = calculatePowerOf2(bitDepth);
    }
    QChar sepChar;
    if (m_groupSeparator == GroupSeparator::Space) sepChar = ' ';
    else if (m_groupSeparator == GroupSeparator::Comma) sepChar = ',';
    else if (m_groupSeparator == GroupSeparator::Dot) sepChar = '.';
    else if (m_groupSeparator == GroupSeparator::Apostrophe) sepChar = '\'';
    if (m_grouping != Grouping::None) {
        int step = (m_grouping == Grouping::Three) ? 3 : 4;
        for (int i = resultStr.length() - step; i > 0; i -= step) {
            resultStr.insert(i, sepChar);
        }
    }
    if (m_base == BaseMode::Base2 && m_unit == Unit::Bit) {
        resultStr += " bit";
    }
    return resultStr;
}
QMenu* GalleryColumnBitDepth::createConfigMenu(QWidget* parent) {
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
        lblPreview->setText(formatBitDepthNumber(24));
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
    QLabel* lblBase = nullptr; QWidget* wBase = nullptr;
    QList<QPushButton*> btnBase; QList<BaseMode> valBase;
    createGroup(0, QObject::tr("底数:"), QList<QPair<QString, BaseMode>>{
        {"2", BaseMode::Base2},
        {QObject::tr("无"), BaseMode::None}
    }, m_base, btnBase, valBase, lblBase, wBase);
    QLabel* lblUnit = nullptr; QWidget* wUnit = nullptr;
    QList<QPushButton*> btnUnit; QList<Unit> valUnit;
    createGroup(1, QObject::tr("单位:"), QList<QPair<QString, Unit>>{
        {"bit", Unit::Bit},
        {QObject::tr("无"), Unit::None}
    }, m_unit, btnUnit, valUnit, lblUnit, wUnit);
    QLabel* lblGrouping = nullptr; QWidget* wGrouping = nullptr;
    QList<QPushButton*> btnGrouping; QList<Grouping> valGrouping;
    createGroup(2, QObject::tr("分组:"), QList<QPair<QString, Grouping>>{
        {"3", Grouping::Three},
        {"4", Grouping::Four},
        {QObject::tr("无"), Grouping::None}
    }, m_grouping, btnGrouping, valGrouping, lblGrouping, wGrouping);
    QLabel* lblSeparator = nullptr; QWidget* wSeparator = nullptr;
    QList<QPushButton*> btnSeparator; QList<GroupSeparator> valSeparator;
    createGroup(3, QObject::tr("分隔符:"), QList<QPair<QString, GroupSeparator>>{
        {",", GroupSeparator::Comma},
        {".", GroupSeparator::Dot},
        {" ", GroupSeparator::Space},
        {"'", GroupSeparator::Apostrophe}
    }, m_groupSeparator, btnSeparator, valSeparator, lblSeparator, wSeparator);
    auto updateDependencyState = [=]() {
        bool enableUnit = (m_base == BaseMode::Base2);
        lblUnit->setEnabled(enableUnit);
        wUnit->setEnabled(enableUnit);
        for (auto* b : btnUnit) b->setEnabled(enableUnit);
        bool enableSep = (m_grouping != Grouping::None);
        lblSeparator->setEnabled(enableSep);
        wSeparator->setEnabled(enableSep);
        for (auto* b : btnSeparator) b->setEnabled(enableSep);
    };
    updateDependencyState();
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
    connectGroup(btnBase, valBase, [this](BaseMode v){ m_base = v; }, [=](){ updateDependencyState(); });
    connectGroup(btnUnit, valUnit, [this](Unit v){ m_unit = v; }, [](){});
    connectGroup(btnGrouping, valGrouping, [this](Grouping v){ m_grouping = v; }, [=](){ updateDependencyState(); });
    connectGroup(btnSeparator, valSeparator, [this](GroupSeparator v){ m_groupSeparator = v; }, [](){});
    refreshPreview();
    action->setDefaultWidget(container);
    menu->addAction(action);
    return menu;
}
void GalleryColumnBitDepth::loadConfig(QSettings& settings) {
    settings.beginGroup("GalleryColumn_BitDepth");
    m_base = static_cast<BaseMode>(settings.value("BaseMode", static_cast<int>(BaseMode::Base2)).toInt());
    m_unit = static_cast<Unit>(settings.value("Unit", static_cast<int>(Unit::Bit)).toInt());
    m_grouping = static_cast<Grouping>(settings.value("Grouping", static_cast<int>(Grouping::Three)).toInt());
    int sepVal = settings.value("GroupSeparator", static_cast<int>(GroupSeparator::Comma)).toInt();
    if (sepVal == 0) m_groupSeparator = GroupSeparator::Comma;
    else m_groupSeparator = static_cast<GroupSeparator>(sepVal);
    settings.endGroup();
}
void GalleryColumnBitDepth::saveConfig(QSettings& settings) const {
    settings.beginGroup("GalleryColumn_BitDepth");
    settings.setValue("BaseMode", static_cast<int>(m_base));
    settings.setValue("Unit", static_cast<int>(m_unit));
    settings.setValue("Grouping", static_cast<int>(m_grouping));
    settings.setValue("GroupSeparator", static_cast<int>(m_groupSeparator));
    settings.endGroup();
}