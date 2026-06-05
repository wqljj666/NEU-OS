#ifndef GUI_MAIN_WINDOW_H
#define GUI_MAIN_WINDOW_H

#include <QMainWindow>
#include <functional>
#include "client/filesystem_models.h"

class IFileSystemClient;
class QLabel;
class QLineEdit;
class QTableWidget;
class QTextEdit;
class QTreeWidget;

class MainWindow : public QMainWindow {
 public:
  explicit MainWindow(IFileSystemClient *client, QWidget *parent = nullptr);
  ~MainWindow() override;

 private:
  void buildUi();
  void refreshAll();
  void refreshStatus();
  void refreshDirectory();
  void refreshTree();
  void refreshStat(const QString &path);
  void showResult(const OperationResult &result);
  void showTextDialog(const QString &title, const QString &text) const;
  QString selectedPath() const;
  QString promptText(const QString &title, const QString &label,
                     const QString &value = QString()) const;
  void withPath(const QString &title, const QString &label,
                const std::function<OperationResult(const std::string &)> &action);

  IFileSystemClient *client_ = nullptr;
  QLabel *user_label_ = nullptr;
  QLabel *group_label_ = nullptr;
  QLineEdit *path_edit_ = nullptr;
  QTreeWidget *tree_ = nullptr;
  QTableWidget *table_ = nullptr;
  QTextEdit *details_ = nullptr;
  QTextEdit *messages_ = nullptr;
};

#endif
