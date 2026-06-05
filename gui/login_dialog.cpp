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
  setWindowTitle("NEU-OS Login");
  resize(380, 200);

  format_ = new QCheckBox("Format a new file system volume");
  user_ = new QLineEdit("root");
  password_ = new QLineEdit("root");
  password_->setEchoMode(QLineEdit::Password);
  message_ = new QLabel("Choose whether to format the volume, then log in.");
  message_->setWordWrap(true);

  auto *form = new QFormLayout;
  form->addRow(format_);
  form->addRow("User", user_);
  form->addRow("Password", password_);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("Login");
  buttons->button(QDialogButtonBox::Cancel)->setText("Cancel");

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
    QMessageBox::critical(this, "Mount Failed", QString::fromStdString(mounted.message));
    return;
  }

  OperationResult logged_in =
      client_->login(user_->text().toStdString(), password_->text().toStdString());
  message_->setText(QString::fromStdString(logged_in.message));
  if (!logged_in.ok) {
    QMessageBox::warning(this, "Login Failed", QString::fromStdString(logged_in.message));
    return;
  }
  accept();
}
