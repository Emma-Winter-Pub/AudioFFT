#pragma once
#include <QWidget>
#include <QEvent>
#include <QStringList>
class QStackedWidget;
class QLineEdit;
class QToolButton;
class QHBoxLayout;
class QCompleter;
class QFileSystemModel;
class QMenu;
class WindowNavBarPathBar : public QWidget {
    Q_OBJECT
public:
    explicit WindowNavBarPathBar(QWidget *parent = nullptr);
    ~WindowNavBarPathBar() override;
    QString currentPath() const { return m_currentPath; }
public slots:
    void setCurrentPath(const QString& path);
signals:
    void pathNavigateRequested(const QString& dirPath);
protected:
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
private slots:
    void onEditReturnPressed();
    void switchToEditMode();
    void switchToBreadcrumbMode();
    void showHistoryMenu();
private:
    void setupUi();
    void retranslateUi();
    void rebuildBreadcrumbs();
    QString normalizePath(const QString& rawPath) const;
    void addRecentPath(const QString& path);
    void showSubdirMenu(QToolButton* sepBtn, const QString& targetPath);
    QString m_currentPath;
    QStringList m_recentPaths;
    QList<QToolButton*> m_sepButtons;
    QStackedWidget*   m_stackedWidget       = nullptr;
    QWidget*          m_breadcrumbContainer = nullptr;
    QHBoxLayout*      m_breadcrumbLayout    = nullptr;
    QLineEdit*        m_pathEdit            = nullptr;
    QCompleter*       m_completer           = nullptr;
    QFileSystemModel* m_completerModel     = nullptr;
    QToolButton*      m_btnHistory          = nullptr;
    QMenu*            m_activeMenu          = nullptr;
    QToolButton*      m_activeMenuOwner     = nullptr;
    bool              m_isMenuTracking      = false;
    bool              m_switchingMenu       = false;
};