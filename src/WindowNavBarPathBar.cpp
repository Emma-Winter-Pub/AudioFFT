#include "WindowNavBarPathBar.h"
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QLineEdit>
#include <QToolButton>
#include <QPushButton>
#include <QLabel>
#include <QDir>
#include <QMenu>
#include <QWidgetAction>
#include <QScrollArea>
#include <QFontMetrics>
#include <QAction>
#include <QFileInfo>
#include <QApplication>
#include <QCompleter>
#include <QFileSystemModel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QAbstractItemView>
#include <algorithm>
namespace {
    struct PathSegment {
        QString displayName;
        QString fullPath;
    };
    const QString MENU_QSS = R"(
        QMenu {
            background-color: #3B4453;
            border: 1px solid #1C222B;
            padding: 0px;
            margin: 0px;
        }
        QMenu::item {
            color: #D9D9D9;
            padding: 4px 20px;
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
    )";
    const QString SCROLL_MENU_ITEM_QSS = R"(
        QWidget {
            background-color: #3B4453;
        }
        QPushButton {
            background-color: transparent;
            color: #D9D9D9;
            border: none;
            text-align: left;
            padding: 0px 16px;
            height: 20px;
            max-height: 20px;
            font-size: 9pt;
        }
        QPushButton:hover {
            background-color: #4A90E2;
            color: #FFFFFF;
        }
    )";
    const QString SCROLL_AREA_QSS = R"(
        QScrollArea,
        QScrollArea > QWidget > QWidget {
            background-color: #3B4453;
            border: none;
        }
        QScrollBar:vertical {
            border: none;
            background: rgb(34, 41, 51);
            width: 10px;
            margin: 0px;
        }
        QScrollBar::handle:vertical {
            background: rgb(78, 90, 110);
            min-height: 20px;
            border-radius: 4px;
        }
        QScrollBar::handle:vertical:hover {
            background: rgb(95, 110, 135);
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
    )";
}
WindowNavBarPathBar::WindowNavBarPathBar(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    retranslateUi();
}
WindowNavBarPathBar::~WindowNavBarPathBar() {
    qApp->removeEventFilter(this);
}
void WindowNavBarPathBar::setupUi() {
    setFixedHeight(22);
    setStyleSheet(R"(
        WindowNavBarPathBar {
            background-color: rgb(78, 90, 110);
            border: 1px solid #2B333E;
        }
        QLineEdit {
            background-color: transparent;
            border: none;
            color: rgb(217, 217, 217);
            font-size: 9pt;
            padding: 2px;
        }
        QToolButton {
            background-color: transparent;
            border: none;
            color: rgb(217, 217, 217);
            font-size: 9pt;
            padding: 0px 4px;
            height: 18px;
            border-radius: 0px;
            outline: none;
        }
        QToolButton:focus {
            background-color: transparent;
        }
        QToolButton:hover {
            background-color: rgb(55, 65, 81);
            color: #FFFFFF;
        }
        QToolButton:pressed {
            background-color: rgb(30, 36, 45);
        }
        QToolButton[class="separatorBtn"] {
            color: #8899A6;
            padding: 0px 2px;
            font-size: 10pt;
            background: transparent;
            outline: none;
        }
        QToolButton[class="separatorBtn"]:focus {
            background-color: transparent;
        }
        QToolButton[class="separatorBtn"]:hover {
            color: #FFFFFF;
            background-color: rgb(55, 65, 81);
        }
    )");
    auto* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(2, 1, 2, 1);
    mainLayout->setSpacing(2);
    m_stackedWidget = new QStackedWidget(this);
    m_breadcrumbContainer = new QWidget(m_stackedWidget);
    m_breadcrumbContainer->setCursor(Qt::IBeamCursor);
    m_breadcrumbContainer->installEventFilter(this);
    m_breadcrumbLayout = new QHBoxLayout(m_breadcrumbContainer);
    m_breadcrumbLayout->setContentsMargins(0, 0, 0, 0);
    m_breadcrumbLayout->setSpacing(1);
    m_breadcrumbLayout->addStretch(1);
    m_stackedWidget->addWidget(m_breadcrumbContainer);
    m_pathEdit = new QLineEdit(m_stackedWidget);
    m_pathEdit->installEventFilter(this);
    m_completerModel = new QFileSystemModel(this);
    m_completerModel->setFilter(QDir::AllDirs | QDir::NoDotAndDotDot);
    m_completerModel->setRootPath("");
    m_completer = new QCompleter(m_completerModel, this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_pathEdit->setCompleter(m_completer);
    m_stackedWidget->addWidget(m_pathEdit);
    m_stackedWidget->setCurrentIndex(0);
    mainLayout->addWidget(m_stackedWidget, 1);
    m_btnHistory = new QToolButton(this);
    m_btnHistory->setText("▼");
    m_btnHistory->setFixedSize(20, 20);
    m_btnHistory->setFocusPolicy(Qt::NoFocus);
    m_btnHistory->setCursor(Qt::PointingHandCursor);
    m_btnHistory->installEventFilter(this);
    mainLayout->addWidget(m_btnHistory);
    connect(m_btnHistory, &QToolButton::clicked, this, &WindowNavBarPathBar::showHistoryMenu);
    connect(m_pathEdit,   &QLineEdit::returnPressed, this, &WindowNavBarPathBar::onEditReturnPressed);
}
void WindowNavBarPathBar::retranslateUi() {
    m_btnHistory->setToolTip(tr("近期访问的位置"));
    m_pathEdit->setPlaceholderText(tr("输入或粘贴路径 按回车跳转"));
}
void WindowNavBarPathBar::changeEvent(QEvent *event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}
QString WindowNavBarPathBar::normalizePath(const QString& rawPath) const {
    if (rawPath.isEmpty()) return QString();
    QString p = QDir::cleanPath(rawPath);
    p.replace('\\', '/');
    return p;
}
void WindowNavBarPathBar::addRecentPath(const QString& path) {
    if (path.isEmpty()) return;
    m_recentPaths.removeAll(path);
    m_recentPaths.prepend(path);
    if (m_recentPaths.size() > 15) {
        m_recentPaths.removeLast();
    }
}
void WindowNavBarPathBar::setCurrentPath(const QString& path) {
    QString normalized = normalizePath(path);
    if (m_currentPath == normalized && m_stackedWidget->currentIndex() == 0) {
        return;
    }
    m_currentPath = normalized;
    m_pathEdit->setText(QDir::toNativeSeparators(m_currentPath));
    addRecentPath(m_currentPath);
    rebuildBreadcrumbs();
    switchToBreadcrumbMode();
}
void WindowNavBarPathBar::rebuildBreadcrumbs() {
    m_sepButtons.clear();
    QLayoutItem* item = nullptr;
    while ((item = m_breadcrumbLayout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }
    if (m_currentPath.isEmpty()) {
        m_breadcrumbLayout->addStretch(1);
        return;
    }
    QList<PathSegment> segments;
    QString clean = m_currentPath;
#ifdef Q_OS_WIN
    if (clean.startsWith("//") || clean.startsWith("\\\\")) {
        QString withoutPrefix = clean.mid(2);
        QStringList parts = withoutPrefix.split('/', Qt::SkipEmptyParts);
        if (!parts.isEmpty()) {
            QString acc = "//" + parts[0];
            segments.append({ parts[0], acc });
            for (int i = 1; i < parts.size(); ++i) {
                acc += "/" + parts[i];
                segments.append({ parts[i], acc });
            }
        }
    } else {
        QStringList parts = clean.split('/', Qt::SkipEmptyParts);
        if (!parts.isEmpty()) {
            QString root = parts[0];
            if (!root.endsWith(':')) root += ":";
            QString acc = root + "/";
            segments.append({ root, acc });
            for (int i = 1; i < parts.size(); ++i) {
                if (i > 1) acc += "/";
                acc += parts[i];
                segments.append({ parts[i], acc });
            }
        }
    }
#else
    QStringList parts = clean.split('/', Qt::SkipEmptyParts);
    QString acc = "";
    segments.append({ "/", "/" });
    for (const QString& part : parts) {
        acc += "/" + part;
        segments.append({ part, acc });
    }
#endif
    for (int i = 0; i < segments.size(); ++i) {
        const auto& seg = segments[i];
        auto* btn = new QToolButton(m_breadcrumbContainer);
        btn->setText(seg.displayName);
        btn->setToolTip(QDir::toNativeSeparators(seg.fullPath));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        QString targetPath = seg.fullPath;
        connect(btn, &QToolButton::clicked, this, [this, targetPath]() {
            emit pathNavigateRequested(targetPath);
        });
        m_breadcrumbLayout->addWidget(btn);
        auto* sepBtn = new QToolButton(m_breadcrumbContainer);
        sepBtn->setText("›");
        sepBtn->setProperty("class", "separatorBtn");
        sepBtn->setProperty("targetPath", targetPath);
        sepBtn->setCursor(Qt::PointingHandCursor);
        sepBtn->setFocusPolicy(Qt::NoFocus);
        m_sepButtons.append(sepBtn);
        connect(sepBtn, &QToolButton::clicked, this, [this, sepBtn, targetPath]() {
            showSubdirMenu(sepBtn, targetPath);
        });
        m_breadcrumbLayout->addWidget(sepBtn);
    }
    m_breadcrumbLayout->addStretch(1);
}
void WindowNavBarPathBar::showSubdirMenu(QToolButton* sepBtn, const QString& targetPath) {
    if (!sepBtn) return;
    if (m_activeMenu) {
        m_switchingMenu = true;
        m_activeMenu->close();
        m_switchingMenu = false;
    }
    QMenu* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setStyleSheet(MENU_QSS);
    m_activeMenu = menu;
    m_activeMenuOwner = sepBtn;
    m_isMenuTracking = true;
    qApp->removeEventFilter(this);
    qApp->installEventFilter(this);
    connect(menu, &QMenu::aboutToHide, this, [this, sepBtn]() {
        if (!m_switchingMenu) {
            m_isMenuTracking = false;
            m_activeMenu = nullptr;
            m_activeMenuOwner = nullptr;
            qApp->removeEventFilter(this);
        }
        sepBtn->update();
    });
    QDir dir(targetPath);
    QStringList subDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    if (subDirs.isEmpty()) {
        QAction* act = menu->addAction(tr("(无子文件夹)"));
        act->setEnabled(false);
    } else {
        QWidgetAction* widgetAction = new QWidgetAction(menu);
        QScrollArea* scrollArea = new QScrollArea();
        QWidget* container = new QWidget(scrollArea);
        container->setStyleSheet(SCROLL_MENU_ITEM_QSS);
        QVBoxLayout* layout = new QVBoxLayout(container);
        layout->setContentsMargins(0, 2, 0, 2);
        layout->setSpacing(0);
        QFontMetrics fm(container->font());
        int maxTextWidth = 140;
        for (const QString& sub : subDirs) {
            QPushButton* itemBtn = new QPushButton(sub, container);
            itemBtn->setCursor(Qt::PointingHandCursor);
            maxTextWidth = std::max(maxTextWidth, fm.horizontalAdvance(sub) + 40);
            QString subTargetPath = dir.filePath(sub);
            subTargetPath = QDir::cleanPath(subTargetPath);
            subTargetPath.replace('\\', '/');
            connect(itemBtn, &QPushButton::clicked, this, [this, menu, subTargetPath]() {
                menu->close();
                emit pathNavigateRequested(subTargetPath);
            });
            layout->addWidget(itemBtn);
        }
        scrollArea->setWidget(container);
        scrollArea->setWidgetResizable(true);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scrollArea->setStyleSheet(SCROLL_AREA_QSS);
        int itemHeight = 20;
        int totalHeight = subDirs.size() * itemHeight + 4;
        scrollArea->setFixedHeight(std::min(totalHeight, 450));
        scrollArea->setFixedWidth(std::min(maxTextWidth, 400));
        widgetAction->setDefaultWidget(scrollArea);
        menu->addAction(widgetAction);
    }
    menu->popup(sepBtn->mapToGlobal(QPoint(0, sepBtn->height())));
}
void WindowNavBarPathBar::showHistoryMenu() {
    if (m_recentPaths.isEmpty()) return;
    QMenu menu(this);
    menu.setStyleSheet(MENU_QSS);
    menu.setFixedWidth(this->width());
    for (const QString& path : m_recentPaths) {
        QAction* act = menu.addAction(QDir::toNativeSeparators(path));
        connect(act, &QAction::triggered, this, [this, path]() {
            emit pathNavigateRequested(path);
        });
    }
    QPoint popupPos = this->mapToGlobal(QPoint(0, this->height()));
    menu.exec(popupPos);
    if (m_btnHistory) {
        m_btnHistory->update();
    }
}
void WindowNavBarPathBar::switchToEditMode() {
    m_pathEdit->setText(QDir::toNativeSeparators(m_currentPath));
    m_stackedWidget->setCurrentIndex(1);
    m_pathEdit->setFocus();
    m_pathEdit->selectAll();
}
void WindowNavBarPathBar::switchToBreadcrumbMode() {
    m_stackedWidget->setCurrentIndex(0);
}
void WindowNavBarPathBar::onEditReturnPressed() {
    QString enteredPath = m_pathEdit->text().trimmed();
    if (enteredPath.isEmpty()) {
        switchToBreadcrumbMode();
        return;
    }
    QDir dir(enteredPath);
    if (dir.exists()) {
        QString validPath = normalizePath(dir.absolutePath());
        switchToBreadcrumbMode();
        emit pathNavigateRequested(validPath);
    } else {
        m_pathEdit->setText(QDir::toNativeSeparators(m_currentPath));
        switchToBreadcrumbMode();
    }
}
bool WindowNavBarPathBar::eventFilter(QObject *watched, QEvent *event) {
    if (m_isMenuTracking && (event->type() == QEvent::MouseMove || event->type() == QEvent::HoverMove)) {
        QPoint globalPos = QCursor::pos();
        for (auto* btn : m_sepButtons) {
            if (btn && btn != m_activeMenuOwner && btn->isVisible()) {
                if (btn->rect().contains(btn->mapFromGlobal(globalPos))) {
                    QString targetPath = btn->property("targetPath").toString();
                    showSubdirMenu(btn, targetPath);
                    break;
                }
            }
        }
    }
    if (watched == m_btnHistory && event->type() == QEvent::Leave) {
        m_btnHistory->update();
    }
    if (watched == m_breadcrumbContainer && event->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton) {
            switchToEditMode();
            return true;
        }
    } else if (watched == m_pathEdit) {
        if (event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Escape) {
                switchToBreadcrumbMode();
                return true;
            }
        } else if (event->type() == QEvent::FocusOut) {
            if (!m_completer->popup() || !m_completer->popup()->isVisible()) {
                switchToBreadcrumbMode();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}