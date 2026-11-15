#pragma once
#include <QWidget>
#include <QEvent>
class QToolButton;
class WindowNavBarButtons : public QWidget {
    Q_OBJECT
public:
    explicit WindowNavBarButtons(QWidget *parent = nullptr);
    ~WindowNavBarButtons() override = default;
public slots:
    void setCanGoBack(bool enable);
    void setCanGoForward(bool enable);
    void setCanGoUp(bool enable);
    void setCanGoDown(bool enable);
signals:
    void backRequested();
    void forwardRequested();
    void upRequested();
    void downRequested();
protected:
    void changeEvent(QEvent *event) override;
private:
    void setupUi();
    void retranslateUi();
    QToolButton* createNavButton();
    QToolButton* m_btnBack    = nullptr;
    QToolButton* m_btnForward = nullptr;
    QToolButton* m_btnUp      = nullptr;
    QToolButton* m_btnDown    = nullptr;
};