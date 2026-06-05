#ifndef GUI_LOGIN_DIALOG_H
#define GUI_LOGIN_DIALOG_H

#include <QDialog>

class IFileSystemClient;
class QCheckBox;
class QLabel;
class QLineEdit;

class LoginDialog : public QDialog {
 public:
  explicit LoginDialog(IFileSystemClient *client, QWidget *parent = nullptr);

 private:
  void handleLogin();

  IFileSystemClient *client_ = nullptr;
  QCheckBox *format_ = nullptr;
  QLineEdit *user_ = nullptr;
  QLineEdit *password_ = nullptr;
  QLabel *message_ = nullptr;
};

#endif
