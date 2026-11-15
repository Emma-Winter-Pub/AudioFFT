#pragma once
#include <QWidget>
#include <QEvent>
class RibbonButton;
class QToolButton;
class QMenu;
class QActionGroup;
class QAction;
enum class PreviewViewMode {
    ExtraLargeIcons,
    LargeIcons,
    MediumIcons,
    SmallIcons,
    List,
    Details,
    Tiles,
    Content
};
Q_DECLARE_METATYPE(PreviewViewMode)
class WindowNavBarViewMode : public QWidget {
    Q_OBJECT
public:
    explicit WindowNavBarViewMode(QWidget *parent = nullptr);
    ~WindowNavBarViewMode() override = default;
    PreviewViewMode currentViewMode() const { return m_currentMode; }
public slots:
    void setViewMode(PreviewViewMode mode);
signals:
    void viewModeChanged(PreviewViewMode mode);
    void restoreLayoutRequested();
protected:
    void changeEvent(QEvent *event) override;
private slots:
    void onModeActionTriggered(QAction* action);
private:
    void setupUi();
    void retranslateUi();
    QString getViewModeName(PreviewViewMode mode) const;
    PreviewViewMode m_currentMode = PreviewViewMode::LargeIcons;
    RibbonButton* m_btnViewMode = nullptr;
    QMenu*        m_menuViewMode = nullptr;
    QActionGroup* m_actionGroup = nullptr;
    QAction* m_actExtraLarge = nullptr;
    QAction* m_actLarge      = nullptr;
    QAction* m_actMedium     = nullptr;
    QAction* m_actSmall      = nullptr;
    QAction* m_actList       = nullptr;
    QAction* m_actDetails    = nullptr;
    QAction* m_actTiles      = nullptr;
    QAction* m_actContent    = nullptr;
    QToolButton* m_btnRestoreLayout = nullptr;
};