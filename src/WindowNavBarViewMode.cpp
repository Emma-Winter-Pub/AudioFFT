#include "WindowNavBarViewMode.h"
#include "RibbonButton.h"
#include <QHBoxLayout>
#include <QMenu>
#include <QActionGroup>
#include <QAction>
#include <QToolButton>
WindowNavBarViewMode::WindowNavBarViewMode(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    retranslateUi();
}
void WindowNavBarViewMode::setupUi() {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    m_btnViewMode = new RibbonButton(tr("视图：大图标"), this);
    m_btnViewMode->setFocusPolicy(Qt::NoFocus);
    m_btnViewMode->setFixedHeight(22);
    m_menuViewMode = new QMenu(this);
    m_menuViewMode->setStyleSheet(R"(
        QMenu {
            background-color: #3B4453;
            border: 1px solid #1C222B;
        }
        QMenu::item {
            color: #D9D9D9;
            padding: 4px 24px 4px 20px;
            font-size: 9pt;
        }
        QMenu::item:selected {
            background-color: #4A90E2;
            color: #FFFFFF;
        }
        QMenu::separator {
            height: 1px;
            background-color: #2B333E;
            margin: 2px 4px;
        }
    )");
    m_actionGroup = new QActionGroup(this);
    m_actionGroup->setExclusive(true);
    auto addModeAction = [this](PreviewViewMode mode) -> QAction* {
        auto* act = new QAction(this);
        act->setCheckable(true);
        act->setData(QVariant::fromValue(mode));
        m_actionGroup->addAction(act);
        m_menuViewMode->addAction(act);
        return act;
    };
    m_actExtraLarge = addModeAction(PreviewViewMode::ExtraLargeIcons);
    m_actLarge      = addModeAction(PreviewViewMode::LargeIcons);
    m_actMedium     = addModeAction(PreviewViewMode::MediumIcons);
    m_actSmall      = addModeAction(PreviewViewMode::SmallIcons);
    m_menuViewMode->addSeparator();
    m_actList       = addModeAction(PreviewViewMode::List);
    m_actDetails    = addModeAction(PreviewViewMode::Details);
    m_actTiles      = addModeAction(PreviewViewMode::Tiles);
    m_actContent    = addModeAction(PreviewViewMode::Content);
    m_actLarge->setChecked(true);
    m_btnViewMode->setMenu(m_menuViewMode);
    layout->addWidget(m_btnViewMode);
    m_btnRestoreLayout = new QToolButton(this);
    m_btnRestoreLayout->setFixedSize(70, 22);
    m_btnRestoreLayout->setFocusPolicy(Qt::NoFocus);
    m_btnRestoreLayout->setCursor(Qt::PointingHandCursor);
    m_btnRestoreLayout->setText("还原布局");
    m_btnRestoreLayout->setStyleSheet(R"(
        QToolButton {
            background-color: rgb(78, 90, 110);
            border: 1px solid #1C222B;
            color: #D9D9D9;
            font-size: 10pt;
            border-radius: 0px;
        }
        QToolButton:hover {
            background-color: rgb(55, 65, 81);
            color: #FFFFFF;
        }
        QToolButton:pressed {
            background-color: rgb(30, 36, 45);
        }
    )");
    layout->addWidget(m_btnRestoreLayout);
    connect(m_actionGroup,      &QActionGroup::triggered, this, &WindowNavBarViewMode::onModeActionTriggered);
    connect(m_btnRestoreLayout, &QToolButton::clicked,    this, &WindowNavBarViewMode::restoreLayoutRequested);
}
void WindowNavBarViewMode::retranslateUi() {
    m_actExtraLarge->setText(tr("超大图标"));
    m_actLarge->setText(tr("大图标"));
    m_actMedium->setText(tr("中等图标"));
    m_actSmall->setText(tr("小图标"));
    m_actList->setText(tr("列表"));
    m_actDetails->setText(tr("详细信息"));
    m_actTiles->setText(tr("平铺"));
    m_actContent->setText(tr("内容"));
    m_btnViewMode->setText(tr("视图：") + getViewModeName(m_currentMode));
    m_btnRestoreLayout->setToolTip(tr("还原默认窗口布局"));
}
QString WindowNavBarViewMode::getViewModeName(PreviewViewMode mode) const {
    switch (mode) {
        case PreviewViewMode::ExtraLargeIcons: return tr("超大图标");
        case PreviewViewMode::LargeIcons:      return tr("大图标");
        case PreviewViewMode::MediumIcons:     return tr("中等图标");
        case PreviewViewMode::SmallIcons:      return tr("小图标");
        case PreviewViewMode::List:            return tr("列表");
        case PreviewViewMode::Details:         return tr("详细信息");
        case PreviewViewMode::Tiles:           return tr("平铺");
        case PreviewViewMode::Content:         return tr("内容");
    }
    return tr("大图标");
}
void WindowNavBarViewMode::changeEvent(QEvent *event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}
void WindowNavBarViewMode::setViewMode(PreviewViewMode mode) {
    if (m_currentMode == mode) return;
    m_currentMode = mode;
    for (QAction* act : m_actionGroup->actions()) {
        if (act->data().value<PreviewViewMode>() == mode) {
            act->setChecked(true);
            break;
        }
    }
    m_btnViewMode->setText(tr("视图：") + getViewModeName(m_currentMode));
    emit viewModeChanged(m_currentMode);
}
void WindowNavBarViewMode::onModeActionTriggered(QAction* action) {
    if (!action) return;
    auto mode = action->data().value<PreviewViewMode>();
    if (m_currentMode != mode) {
        m_currentMode = mode;
        m_btnViewMode->setText(tr("视图：") + getViewModeName(m_currentMode));
        emit viewModeChanged(m_currentMode);
    }
}