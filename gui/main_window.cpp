#include "main_window.h"
#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QStatusBar>
#include <QSplitter>
#include <QTableWidget>
#include <QTextEdit>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include "client/filesystem_client.h"

namespace {

QString modeText(int mode) { return QString("%1").arg(mode, 3, 8, QLatin1Char('0')); }

QString openModeText(int mode) {
  if ((mode & 1) && (mode & 2)) {
    return "rw";
  }
  if (mode & 1) {
    return "r";
  }
  if (mode & 2) {
    return "w";
  }
  return "-";
}

QString joinNumbers(const std::vector<int> &numbers) {
  if (numbers.empty()) {
    return "0";
  }

  QStringList values;
  for (int number : numbers) {
    values << QString::number(number);
  }
  return values.join(", ");
}

QString joinPath(const QString &base, const QString &name) {
  if (base.isEmpty() || base == "/") {
    return "/" + name;
  }
  return base + "/" + name;
}

void appendLine(QString *text, const QString &label, const QString &value) {
  if (text == nullptr) {
    return;
  }
  *text += label + ": " + value + "\n";
}

}  // namespace

MainWindow::MainWindow(IFileSystemClient *client, QWidget *parent)
    : QMainWindow(parent), client_(client) {
  buildUi();
  refreshAll();
}

MainWindow::~MainWindow() {
  if (client_ != nullptr) {
    client_->close();
  }
}

void MainWindow::buildUi() {
  setWindowTitle("NEU-OS FileSystem UI");
  resize(1380, 860);

  auto *toolbar = addToolBar("Common");
  toolbar->setMovable(false);

  auto createAction = [this, toolbar](QMenu *menu, const QString &text,
                                      const std::function<void()> &callback,
                                      bool add_to_toolbar = false) {
    auto *action = new QAction(text, this);
    menu->addAction(action);
    if (add_to_toolbar) {
      toolbar->addAction(action);
    }
    connect(action, &QAction::triggered, this, [callback]() { callback(); });
    return action;
  };

  QMenu *navigate_menu = menuBar()->addMenu("Navigate");
  QMenu *file_menu = menuBar()->addMenu("File");
  QMenu *directory_menu = menuBar()->addMenu("Directory");
  QMenu *metadata_menu = menuBar()->addMenu("Metadata");
  QMenu *user_menu = menuBar()->addMenu("Users");
  QMenu *system_menu = menuBar()->addMenu("System");

  createAction(navigate_menu, "Up", [this]() {
    showResult(client_->changeDirectory(".."));
    refreshAll();
  }, true);
  createAction(navigate_menu, "Refresh", [this]() { refreshAll(); }, true);
  createAction(navigate_menu, "Show Tree", [this]() {
    QString target = promptText("Show Tree", "Path", QString::fromStdString(client_->currentPath()));
    if (target.isNull()) {
      return;
    }
    std::string tree_text;
    OperationResult result = client_->tree(target.toStdString(), &tree_text);
    showResult(result);
    if (result.ok) {
      showTextDialog("Directory Tree", QString::fromStdString(tree_text));
    }
  });

  createAction(file_menu, "Create File", [this]() {
    QString path = promptText("Create File", "File path", selectedPath());
    if (!path.isEmpty()) {
      showResult(client_->createFile(path.toStdString(), ""));
      refreshAll();
    }
  }, true);
  createAction(file_menu, "Create File With Content", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Create File With Content");
    auto *path = new QLineEdit(selectedPath());
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("File path", path);
    form->addRow("Content", content);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->createFile(path->text().toStdString(), content->toPlainText().toStdString()));
      refreshAll();
    }
  });
  createAction(file_menu, "Open File", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("Open File", "File path");
    }
    if (path.isEmpty()) {
      return;
    }
    bool ok = false;
    QStringList modes = {"rw", "r", "w", "a"};
    QString mode = QInputDialog::getItem(this, "Open Mode", "Mode", modes, 0, false, &ok);
    if (ok) {
      showResult(client_->openFile(path.toStdString(), mode.toStdString()));
      refreshAll();
    }
  }, true);
  createAction(file_menu, "Close File", [this]() {
    withPath("Close File", "File path", [this](const std::string &path) {
      return client_->closeFile(path);
    });
  });
  createAction(file_menu, "Read File", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("Read File", "File path");
    }
    if (path.isEmpty()) {
      return;
    }
    std::string content;
    OperationResult result = client_->readFile(path.toStdString(), &content);
    showResult(result);
    if (result.ok) {
      showTextDialog("File Content: " + path, QString::fromStdString(content));
    }
  }, true);
  createAction(file_menu, "Write File", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Write File");
    auto *path = new QLineEdit(selectedPath());
    auto *position = new QLineEdit("0");
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("File path", path);
    form->addRow("Offset", position);
    form->addRow("Content", content);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->writeFile(path->text().toStdString(), position->text().toInt(),
                                    content->toPlainText().toStdString()));
      refreshAll();
    }
  }, true);
  createAction(file_menu, "Append To File", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Append To File");
    auto *path = new QLineEdit(selectedPath());
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("File path", path);
    form->addRow("Content", content);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->appendFile(path->text().toStdString(), content->toPlainText().toStdString()));
      refreshAll();
    }
  });
  createAction(file_menu, "Import Local File", [this]() {
    QString local = QFileDialog::getOpenFileName(this, "Choose Local File");
    if (local.isEmpty()) {
      return;
    }
    QString destination = promptText("Import Local File", "Destination file path", selectedPath());
    if (destination.isEmpty()) {
      return;
    }
    showResult(client_->loadLocalFile(local.toStdString(), destination.toStdString()));
    refreshAll();
  }, true);
  createAction(file_menu, "Delete File", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("Delete File", "File path");
    }
    if (!path.isEmpty() &&
        QMessageBox::question(this, "Delete File", "Delete " + path + "?") == QMessageBox::Yes) {
      showResult(client_->deleteFile(path.toStdString()));
      refreshAll();
    }
  });

  createAction(directory_menu, "Create Directory", [this]() {
    QString path = promptText("Create Directory", "Directory path");
    if (!path.isEmpty()) {
      showResult(client_->createDirectory(path.toStdString()));
      refreshAll();
    }
  }, true);
  createAction(directory_menu, "Delete Directory", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("Delete Directory", "Directory path");
    }
    if (!path.isEmpty() &&
        QMessageBox::question(this, "Delete Directory",
                              "Recursively delete " + path + "?") == QMessageBox::Yes) {
      showResult(client_->deleteDirectory(path.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "Rename", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("Rename", "Source path");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination = promptText("Rename", "Destination path", source);
    if (!destination.isEmpty()) {
      showResult(client_->rename(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "Copy", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("Copy", "Source path");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination =
        promptText("Copy", "Destination directory", QString::fromStdString(client_->currentPath()));
    if (!destination.isEmpty()) {
      showResult(client_->copy(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "Move", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("Move", "Source path");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination =
        promptText("Move", "Destination directory", QString::fromStdString(client_->currentPath()));
    if (!destination.isEmpty()) {
      showResult(client_->move(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "Create Hard Link", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("Create Hard Link", "Source path");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination = promptText("Create Hard Link", "Link path");
    if (!destination.isEmpty()) {
      showResult(client_->link(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });

  createAction(metadata_menu, "chmod", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("chmod", "Path");
    }
    if (path.isEmpty()) {
      return;
    }
    bool ok = false;
    QString mode = QInputDialog::getText(this, "chmod", "Mode (octal)", QLineEdit::Normal, "600", &ok);
    if (ok && !mode.isEmpty()) {
      showResult(client_->chmod(path.toStdString(), mode.toInt(nullptr, 8)));
      refreshAll();
    }
  });
  createAction(metadata_menu, "chgrp", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("chgrp", "Path");
    }
    if (path.isEmpty()) {
      return;
    }
    QString group = promptText("chgrp", "Group");
    if (!group.isEmpty()) {
      showResult(client_->chgrp(path.toStdString(), group.toStdString()));
      refreshAll();
    }
  });

  createAction(user_menu, "Show Users And Groups", [this]() {
    std::vector<UserInfo> users;
    std::vector<GroupInfo> groups;
    OperationResult user_result = client_->listUsers(&users);
    OperationResult group_result = client_->listGroups(&groups);
    showResult(user_result.ok ? group_result : user_result);
    if (!user_result.ok || !group_result.ok) {
      return;
    }

    QString text = "Users\n";
    for (const auto &user : users) {
      text += QString("  %1 (parent: %2)\n")
                  .arg(QString::fromStdString(user.name), QString::fromStdString(user.parent));
    }
    text += "\nGroups\n";
    for (const auto &group : groups) {
      QString user = group.user.empty() ? "-" : QString::fromStdString(group.user);
      text += QString("  %1 -> %2\n").arg(QString::fromStdString(group.name), user);
    }
    showTextDialog("Users And Groups", text);
  });
  createAction(user_menu, "Add User", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Add User");
    auto *name = new QLineEdit;
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("User", name);
    form->addRow("Password", password);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->addUser(name->text().toStdString(), password->text().toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "Delete User", [this]() {
    QString user = promptText("Delete User", "User");
    if (!user.isEmpty()) {
      showResult(client_->deleteUser(user.toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "Change Password", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Change Password");
    auto *user = new QLineEdit(QString::fromStdString(client_->currentUser()));
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("User", user);
    form->addRow("New password", password);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->changePassword(user->text().toStdString(), password->text().toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "Add Group", [this]() {
    QString group = promptText("Add Group", "Group name");
    if (!group.isEmpty()) {
      showResult(client_->addGroup(group.toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "Add User To Group", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Add User To Group");
    auto *user = new QLineEdit;
    auto *group = new QLineEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("User", user);
    form->addRow("Group", group);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->addUserToGroup(user->text().toStdString(), group->text().toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "Switch User", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("Switch User");
    auto *user = new QLineEdit;
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("User", user);
    form->addRow("Password", password);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->login(user->text().toStdString(), password->text().toStdString()));
      refreshAll();
    }
  });

  createAction(system_menu, "Toggle Log", [this]() {
    showResult(client_->toggleLog());
    refreshAll();
  });
  createAction(system_menu, "Format Volume", [this]() {
    if (QMessageBox::question(this, "Format Volume",
                              "This will erase the current file system. Continue?") ==
        QMessageBox::Yes) {
      showResult(client_->formatVolume());
      refreshAll();
    }
  });
  createAction(system_menu, "Exit", [this]() { close(); });

  auto *top = new QWidget;
  auto *top_layout = new QHBoxLayout;
  user_label_ = new QLabel;
  group_label_ = new QLabel;
  path_edit_ = new QLineEdit;
  auto *go = new QPushButton("Go");
  top_layout->addWidget(user_label_);
  top_layout->addWidget(group_label_);
  top_layout->addWidget(new QLabel("Path"));
  top_layout->addWidget(path_edit_, 1);
  top_layout->addWidget(go);
  top->setLayout(top_layout);

  connect(go, &QPushButton::clicked, this, [this]() {
    showResult(client_->changeDirectory(path_edit_->text().toStdString()));
    refreshAll();
  });

  tree_ = new QTreeWidget;
  tree_->setHeaderLabel("Current Directory");

  table_ = new QTableWidget;
  table_->setColumnCount(8);
  table_->setHorizontalHeaderLabels(
      {"Name", "Type", "Size", "Owner", "Group", "Mode", "Inode", "Links"});
  table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table_->setSelectionMode(QAbstractItemView::SingleSelection);

  details_ = new QTextEdit;
  details_->setReadOnly(true);
  details_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

  messages_ = new QTextEdit;
  messages_->setReadOnly(true);
  messages_->setMaximumHeight(140);
  messages_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

  auto *splitter = new QSplitter;
  splitter->addWidget(tree_);
  splitter->addWidget(table_);
  splitter->addWidget(details_);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 3);
  splitter->setStretchFactor(2, 2);

  auto *central = new QWidget;
  auto *layout = new QVBoxLayout;
  layout->addWidget(top);
  layout->addWidget(splitter, 1);
  layout->addWidget(messages_);
  central->setLayout(layout);
  setCentralWidget(central);

  connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
    if (row < 0 || table_->item(row, 0) == nullptr) {
      return;
    }
    QString type = table_->item(row, 1)->text();
    QString path = selectedPath();
    if (type == "DIRE") {
      showResult(client_->changeDirectory(path.toStdString()));
      refreshAll();
    } else {
      std::string content;
      OperationResult result = client_->readFile(path.toStdString(), &content);
      showResult(result);
      if (result.ok) {
        showTextDialog("File Content: " + path, QString::fromStdString(content));
      } else {
        refreshStat(path);
      }
    }
  });

  connect(table_, &QTableWidget::itemSelectionChanged, this, [this]() {
    QString path = selectedPath();
    if (!path.isEmpty()) {
      refreshStat(path);
    }
  });

  connect(tree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item, int) {
    if (item == nullptr) {
      return;
    }
    QString path = item->data(0, Qt::UserRole).toString();
    if (!path.isEmpty()) {
      showResult(client_->changeDirectory(path.toStdString()));
      refreshAll();
    }
  });
}

void MainWindow::refreshAll() {
  refreshStatus();
  refreshDirectory();
  refreshTree();
  QString path = selectedPath();
  if (path.isEmpty()) {
    path = QString::fromStdString(client_->currentPath());
  }
  refreshStat(path);
}

void MainWindow::refreshStatus() {
  user_label_->setText("User: " + QString::fromStdString(client_->currentUser()));
  group_label_->setText("Group: " + QString::fromStdString(client_->currentGroup()) +
                        " | Log: " + QString(client_->logEnabled() ? "on" : "off"));
  path_edit_->setText(QString::fromStdString(client_->currentPath()));
}

void MainWindow::refreshDirectory() {
  std::vector<DirectoryEntryInfo> entries;
  OperationResult result = client_->listDirectory(&entries);
  if (!result.ok) {
    showResult(result);
  }

  table_->clearContents();
  table_->setRowCount(static_cast<int>(entries.size()));
  QString current_path = QString::fromStdString(client_->currentPath());
  for (int row = 0; row < static_cast<int>(entries.size()); ++row) {
    const DirectoryEntryInfo &entry = entries[static_cast<size_t>(row)];
    QString full_path = joinPath(current_path, QString::fromStdString(entry.name));
    QStringList columns = {
        QString::fromStdString(entry.name), QString::fromStdString(entry.type),
        QString::number(entry.size),        QString::fromStdString(entry.owner),
        QString::fromStdString(entry.group), modeText(entry.mode),
        QString::number(entry.inode),       QString::number(entry.link_count),
    };
    for (int column = 0; column < columns.size(); ++column) {
      auto *item = new QTableWidgetItem(columns[column]);
      if (column == 0) {
        item->setData(Qt::UserRole, full_path);
      }
      table_->setItem(row, column, item);
    }
  }
}

void MainWindow::refreshTree() {
  tree_->clear();
  QString current_path = QString::fromStdString(client_->currentPath());
  auto *root = new QTreeWidgetItem({current_path});
  root->setData(0, Qt::UserRole, current_path);
  tree_->addTopLevelItem(root);

  for (int row = 0; row < table_->rowCount(); ++row) {
    if (table_->item(row, 1) != nullptr && table_->item(row, 1)->text() == "DIRE") {
      auto *child = new QTreeWidgetItem({table_->item(row, 0)->text()});
      child->setData(0, Qt::UserRole, table_->item(row, 0)->data(Qt::UserRole));
      root->addChild(child);
    }
  }
  tree_->expandAll();
}

void MainWindow::refreshStat(const QString &path) {
  FileInfo info;
  OperationResult stat_result = client_->stat(path.toStdString(), &info);
  if (!stat_result.ok) {
    showResult(stat_result);
    details_->clear();
    return;
  }

  QString text;
  appendLine(&text, "name", QString::fromStdString(info.name));
  appendLine(&text, "type", QString::fromStdString(info.type));
  appendLine(&text, "inode", QString::number(info.inode));
  appendLine(&text, "owner", QString::fromStdString(info.owner));
  appendLine(&text, "group", QString::fromStdString(info.group));
  appendLine(&text, "mode", modeText(info.mode));
  appendLine(&text, "size", QString::number(info.size));
  appendLine(&text, "links", QString::number(info.link_count));
  appendLine(&text, "direct", joinNumbers(info.direct_blocks));
  appendLine(&text, "single", QString::number(info.single_index));
  appendLine(&text, "single_data", joinNumbers(info.single_data_blocks));
  appendLine(&text, "double", QString::number(info.double_index));
  appendLine(&text, "double_index", joinNumbers(info.double_index_blocks));
  appendLine(&text, "double_data", joinNumbers(info.double_data_blocks));
  appendLine(&text, "triple", QString::number(info.triple_index));
  appendLine(&text, "triple_index", joinNumbers(info.triple_index_blocks));
  appendLine(&text, "triple_data", joinNumbers(info.triple_data_blocks));

  VolumeUsageInfo usage;
  if (client_->diskUsage(&usage).ok) {
    text += "\n[volume]\n";
    appendLine(&text, "blocks used/free",
               QString("%1 / %2").arg(usage.used_blocks).arg(usage.free_blocks));
    appendLine(&text, "inodes used/free",
               QString("%1 / %2").arg(usage.used_inodes).arg(usage.free_inodes));
    appendLine(&text, "block size", QString::number(usage.block_size));
    appendLine(&text, "max file size", QString::number(usage.max_file_size));
  }

  std::vector<OpenFileInfo> open_files;
  if (client_->openFiles(&open_files).ok) {
    text += "\n[open files]\n";
    if (open_files.empty()) {
      text += "(none)\n";
    } else {
      for (const auto &file : open_files) {
        text += QString("inode=%1 mode=%2\n").arg(file.inode).arg(openModeText(file.mode));
      }
    }
  }

  details_->setText(text);
}

void MainWindow::showResult(const OperationResult &result) {
  QString line = QString("[%1] %2").arg(result.ok ? "OK" : "FAIL",
                                        QString::fromStdString(result.message));
  statusBar()->showMessage(line, 5000);
  messages_->append(line);
  if (!result.ok) {
    QMessageBox::warning(this, "Operation Failed", QString::fromStdString(result.message));
  }
}

void MainWindow::showTextDialog(const QString &title, const QString &text) const {
  QDialog dialog(const_cast<MainWindow *>(this));
  dialog.setWindowTitle(title);
  dialog.resize(760, 520);
  auto *viewer = new QTextEdit(text);
  viewer->setReadOnly(true);
  viewer->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  auto *layout = new QVBoxLayout;
  layout->addWidget(viewer);
  dialog.setLayout(layout);
  dialog.exec();
}

QString MainWindow::selectedPath() const {
  QList<QTableWidgetSelectionRange> ranges = table_->selectedRanges();
  if (ranges.empty()) {
    return "";
  }
  int row = ranges.first().topRow();
  QTableWidgetItem *item = table_->item(row, 0);
  return item == nullptr ? QString() : item->data(Qt::UserRole).toString();
}

QString MainWindow::promptText(const QString &title, const QString &label, const QString &value) const {
  bool ok = false;
  QString text = QInputDialog::getText(const_cast<MainWindow *>(this), title, label,
                                       QLineEdit::Normal, value, &ok);
  return ok ? text : QString();
}

void MainWindow::withPath(const QString &title, const QString &label,
                          const std::function<OperationResult(const std::string &)> &action) {
  QString path = selectedPath();
  if (path.isEmpty()) {
    path = promptText(title, label, QString::fromStdString(client_->currentPath()));
  }
  if (!path.isEmpty()) {
    showResult(action(path.toStdString()));
    refreshAll();
  }
}
