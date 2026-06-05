#include <QApplication>
#include "client/local_filesystem_client.h"
#include "login_dialog.h"
#include "main_window.h"

int main(int argc, char **argv) {
  QApplication app(argc, argv);

  LocalFileSystemClient client;
  LoginDialog login(&client);
  if (login.exec() != QDialog::Accepted) {
    return 1;
  }

  MainWindow window(&client);
  window.show();
  return app.exec();
}
