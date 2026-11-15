#pragma once
#include <QWidget>
#include <QModelIndex>
class QTreeView;
class WindowDirTreeModel;
class WindowDirTreeWidget : public QWidget {
    Q_OBJECT
public:
    explicit WindowDirTreeWidget(QWidget *parent = nullptr);
    ~WindowDirTreeWidget() override = default;
    QString currentSelectedPath() const;
public slots:
    void setCurrentDirectory(const QString& path);
    void refresh();
signals:
    void directorySelected(const QString& dirPath);
    void exportFolderRequested(const QString& dirPath);
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
private slots:
    void onItemClicked(const QModelIndex &index);
    void showContextMenu(const QPoint &pos);
private:
    void setupUi();
    void setupModel();
    QTreeView*                m_treeView = nullptr;
    WindowDirTreeModel* m_treeModel = nullptr;
    bool                      m_blockSelectionSignal = false;
};