#include "login_dialog.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include "client/filesystem_client.h"

LoginDialog::LoginDialog(IFileSystemClient *client, QWidget *parent)
    : QDialog(parent), client_(client) {
  setWindowTitle("NEU-OS 文件系统登录");
  resize(380, 200);

  format_ = new QCheckBox("初始化新的文件系统卷");
  user_ = new QLineEdit("root");
  password_ = new QLineEdit("root");
  password_->setEchoMode(QLineEdit::Password);
  message_ = new QLabel("请选择是否初始化文件系统卷，然后登录。");
  message_->setWordWrap(true);

  auto *form = new QFormLayout;
  form->addRow(format_);
  form->addRow("用户名", user_);
  form->addRow("密码", password_);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("登录");
  buttons->button(QDialogButtonBox::Cancel)->setText("取消");

  auto *layout = new QVBoxLayout;
  layout->addLayout(form);
  layout->addWidget(message_);
  layout->addWidget(buttons);
  setLayout(layout);

  connect(buttons, &QDialogButtonBox::accepted, this, [this]() { handleLogin(); });
  connect(buttons, &QDialogButtonBox::rejected, this, [this]() { reject(); });
}

void LoginDialog::handleLogin() {
  OperationResult mounted = client_->mount(format_->isChecked());
  if (!mounted.ok) {
    QMessageBox::critical(this, "挂载失败", QString::fromStdString(mounted.message));
    return;
  }

  OperationResult logged_in =
      client_->login(user_->text().toStdString(), password_->text().toStdString());
  message_->setText(QString::fromStdString(logged_in.message));
  if (!logged_in.ok) {
    QMessageBox::warning(this, "登录失败", QString::fromStdString(logged_in.message));
    return;
  }
  accept();
}
