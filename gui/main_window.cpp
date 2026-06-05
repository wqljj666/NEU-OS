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
#include <QVector>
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

QString cleanTreeNodeName(QString name) {
  if (name.endsWith('/')) {
    name.chop(1);
  }
  return name;
}

int treeLineDepth(const QString &line) {
  int marker = line.indexOf("|-- ");
  if (marker < 0) {
    marker = line.indexOf("`-- ");
  }
  if (marker < 0) {
    return 0;
  }
  return marker / 4 + 1;
}

QString treeLineName(QString line) {
  int marker = line.indexOf("|-- ");
  if (marker >= 0) {
    return line.mid(marker + 4);
  }
  marker = line.indexOf("`-- ");
  if (marker >= 0) {
    return line.mid(marker + 4);
  }
  return line.trimmed();
}

void appendLine(QString *text, const QString &label, const QString &value) {
  if (text == nullptr) {
    return;
  }
  *text += label + ": " + value + "\n";
}

void setDialogButtonsChinese(QDialogButtonBox *buttons) {
  if (buttons == nullptr) {
    return;
  }
  if (QPushButton *ok = buttons->button(QDialogButtonBox::Ok)) {
    ok->setText("确定");
  }
  if (QPushButton *cancel = buttons->button(QDialogButtonBox::Cancel)) {
    cancel->setText("取消");
  }
}

bool confirmQuestion(QWidget *parent, const QString &title, const QString &message) {
  QMessageBox box(parent);
  box.setWindowTitle(title);
  box.setText(message);
  box.setIcon(QMessageBox::Question);
  QPushButton *ok = box.addButton("确定", QMessageBox::YesRole);
  box.addButton("取消", QMessageBox::NoRole);
  box.exec();
  return box.clickedButton() == ok;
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
  setWindowTitle("NEU-OS 文件系统图形界面");
  resize(1380, 860);

  auto *toolbar = addToolBar("常用操作");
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

  QMenu *navigate_menu = menuBar()->addMenu("导航");
  QMenu *file_menu = menuBar()->addMenu("文件");
  QMenu *directory_menu = menuBar()->addMenu("目录");
  QMenu *metadata_menu = menuBar()->addMenu("属性");
  QMenu *user_menu = menuBar()->addMenu("用户");
  QMenu *system_menu = menuBar()->addMenu("系统");

  createAction(navigate_menu, "返回上级", [this]() {
    showResult(client_->changeDirectory(".."));
    refreshAll();
  }, true);
  createAction(navigate_menu, "刷新", [this]() { refreshAll(); }, true);
  createAction(navigate_menu, "显示目录树", [this]() {
    QString target = promptText("显示目录树", "路径", QString::fromStdString(client_->currentPath()));
    if (target.isNull()) {
      return;
    }
    std::string tree_text;
    OperationResult result = client_->tree(target.toStdString(), &tree_text);
    showResult(result);
    if (result.ok) {
      showTextDialog("目录树", QString::fromStdString(tree_text));
    }
  });

  createAction(file_menu, "创建文件", [this]() {
    QString path = promptText("创建文件", "文件路径", selectedPath());
    if (!path.isEmpty()) {
      showResult(client_->createFile(path.toStdString(), ""));
      refreshAll();
    }
  }, true);
  createAction(file_menu, "创建文件并写入内容", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("创建文件并写入内容");
    auto *path = new QLineEdit(selectedPath());
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("文件路径", path);
    form->addRow("内容", content);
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
  createAction(file_menu, "打开文件", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("打开文件", "文件路径");
    }
    if (path.isEmpty()) {
      return;
    }
    QString mode = promptText("打开模式", "模式（rw/r/w/a）", "rw");
    if (!mode.isNull() && !mode.isEmpty()) {
      showResult(client_->openFile(path.toStdString(), mode.toStdString()));
      refreshAll();
    }
  }, true);
  createAction(file_menu, "关闭文件", [this]() {
    withPath("关闭文件", "文件路径", [this](const std::string &path) {
      return client_->closeFile(path);
    });
  });
  createAction(file_menu, "读取文件", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("读取文件", "文件路径");
    }
    if (path.isEmpty()) {
      return;
    }
    std::string content;
    OperationResult result = client_->readFile(path.toStdString(), &content);
    showResult(result);
    if (result.ok) {
      showTextDialog("文件内容：" + path, QString::fromStdString(content));
    }
  }, true);
  createAction(file_menu, "写入文件", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("写入文件");
    auto *path = new QLineEdit(selectedPath());
    auto *position = new QLineEdit("0");
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("文件路径", path);
    form->addRow("偏移量", position);
    form->addRow("内容", content);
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
  createAction(file_menu, "追加到文件", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("追加到文件");
    auto *path = new QLineEdit(selectedPath());
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("文件路径", path);
    form->addRow("内容", content);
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
  createAction(file_menu, "导入本地文件", [this]() {
    QString local = QFileDialog::getOpenFileName(this, "选择本地文件");
    if (local.isEmpty()) {
      return;
    }
    QString destination = promptText("导入本地文件", "目标文件路径", selectedPath());
    if (destination.isEmpty()) {
      return;
    }
    showResult(client_->loadLocalFile(local.toStdString(), destination.toStdString()));
    refreshAll();
  }, true);
  createAction(file_menu, "删除文件", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("删除文件", "文件路径");
    }
    if (!path.isEmpty() && confirmQuestion(this, "删除文件", "确定删除 " + path + " 吗？")) {
      showResult(client_->deleteFile(path.toStdString()));
      refreshAll();
    }
  });

  createAction(directory_menu, "创建目录", [this]() {
    QString path = promptText("创建目录", "目录路径");
    if (!path.isEmpty()) {
      showResult(client_->createDirectory(path.toStdString()));
      refreshAll();
    }
  }, true);
  createAction(directory_menu, "删除目录", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("删除目录", "目录路径");
    }
    if (!path.isEmpty() && confirmQuestion(this, "删除目录", "确定递归删除 " + path + " 吗？")) {
      showResult(client_->deleteDirectory(path.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "重命名", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("重命名", "源路径");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination = promptText("重命名", "目标路径", source);
    if (!destination.isEmpty()) {
      showResult(client_->rename(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "复制", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("复制", "源路径");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination =
        promptText("复制", "目标目录", QString::fromStdString(client_->currentPath()));
    if (!destination.isEmpty()) {
      showResult(client_->copy(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "移动", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("移动", "源路径");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination =
        promptText("移动", "目标目录", QString::fromStdString(client_->currentPath()));
    if (!destination.isEmpty()) {
      showResult(client_->move(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  createAction(directory_menu, "创建硬链接", [this]() {
    QString source = selectedPath();
    if (source.isEmpty()) {
      source = promptText("创建硬链接", "源路径");
    }
    if (source.isEmpty()) {
      return;
    }
    QString destination = promptText("创建硬链接", "链接路径");
    if (!destination.isEmpty()) {
      showResult(client_->link(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });

  createAction(metadata_menu, "chmod", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("chmod", "路径");
    }
    if (path.isEmpty()) {
      return;
    }
    QString current_mode = "600";
    FileInfo info;
    if (client_->stat(path.toStdString(), &info).ok) {
      current_mode = modeText(info.mode);
    }
    QString mode = promptText("chmod", "权限模式（八进制）", current_mode);
    if (!mode.isNull() && !mode.isEmpty()) {
      showResult(client_->chmod(path.toStdString(), mode.toInt(nullptr, 8)));
      refreshAll();
    }
  });
  createAction(metadata_menu, "chgrp", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("chgrp", "路径");
    }
    if (path.isEmpty()) {
      return;
    }
    QString group = promptText("chgrp", "用户组");
    if (!group.isEmpty()) {
      showResult(client_->chgrp(path.toStdString(), group.toStdString()));
      refreshAll();
    }
  });

  createAction(user_menu, "显示用户和用户组", [this]() {
    std::vector<UserInfo> users;
    std::vector<GroupInfo> groups;
    OperationResult user_result = client_->listUsers(&users);
    OperationResult group_result = client_->listGroups(&groups);
    showResult(user_result.ok ? group_result : user_result);
    if (!user_result.ok || !group_result.ok) {
      return;
    }

    QString text = "用户列表\n";
    for (const auto &user : users) {
      text += QString("  %1（上级：%2）\n")
                  .arg(QString::fromStdString(user.name), QString::fromStdString(user.parent));
    }
    text += "\n用户组列表\n";
    for (const auto &group : groups) {
      QString user = group.user.empty() ? "-" : QString::fromStdString(group.user);
      text += QString("  %1 -> %2\n").arg(QString::fromStdString(group.name), user);
    }
    showTextDialog("用户和用户组", text);
  });
  createAction(user_menu, "添加用户", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("添加用户");
    auto *name = new QLineEdit;
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("用户名", name);
    form->addRow("密码", password);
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
  createAction(user_menu, "删除用户", [this]() {
    QString user = promptText("删除用户", "用户名");
    if (!user.isEmpty()) {
      showResult(client_->deleteUser(user.toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "修改密码", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("修改密码");
    auto *user = new QLineEdit(QString::fromStdString(client_->currentUser()));
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("用户名", user);
    form->addRow("新密码", password);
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
  createAction(user_menu, "添加用户组", [this]() {
    QString group = promptText("添加用户组", "用户组名");
    if (!group.isEmpty()) {
      showResult(client_->addGroup(group.toStdString()));
      refreshAll();
    }
  });
  createAction(user_menu, "用户加入用户组", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("用户加入用户组");
    auto *user = new QLineEdit;
    auto *group = new QLineEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("用户名", user);
    form->addRow("用户组", group);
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
  createAction(user_menu, "切换用户", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("切换用户");
    auto *user = new QLineEdit;
    auto *password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    setDialogButtonsChinese(buttons);
    auto *form = new QFormLayout;
    form->addRow("用户名", user);
    form->addRow("密码", password);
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

  createAction(system_menu, "开关日志", [this]() {
    showResult(client_->toggleLog());
    refreshAll();
  });
  createAction(system_menu, "格式化文件系统卷", [this]() {
    if (confirmQuestion(this, "格式化文件系统卷", "这会清空当前文件系统，是否继续？")) {
      showResult(client_->formatVolume());
      refreshAll();
    }
  });
  createAction(system_menu, "退出", [this]() { close(); });

  auto *top = new QWidget;
  auto *top_layout = new QHBoxLayout;
  user_label_ = new QLabel;
  group_label_ = new QLabel;
  path_edit_ = new QLineEdit;
  auto *go = new QPushButton("进入");
  top_layout->addWidget(user_label_);
  top_layout->addWidget(group_label_);
  top_layout->addWidget(new QLabel("路径"));
  top_layout->addWidget(path_edit_, 1);
  top_layout->addWidget(go);
  top->setLayout(top_layout);

  connect(go, &QPushButton::clicked, this, [this]() {
    showResult(client_->changeDirectory(path_edit_->text().toStdString()));
    refreshAll();
  });

  tree_ = new QTreeWidget;
  tree_->setHeaderLabel("当前目录");

  table_ = new QTableWidget;
  table_->setColumnCount(8);
  table_->setHorizontalHeaderLabels(
      {"名称", "类型", "大小", "所有者", "用户组", "权限", "Inode", "链接数"});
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
        showTextDialog("文件内容：" + path, QString::fromStdString(content));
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
    bool is_dir = item->data(0, Qt::UserRole + 1).toBool();
    if (!path.isEmpty() && is_dir) {
      showResult(client_->changeDirectory(path.toStdString()));
      refreshAll();
    } else if (!path.isEmpty()) {
      refreshStat(path);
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
  user_label_->setText("当前用户：" + QString::fromStdString(client_->currentUser()));
  group_label_->setText("当前用户组：" + QString::fromStdString(client_->currentGroup()) +
                        " | 日志：" + QString(client_->logEnabled() ? "开" : "关"));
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

  std::string tree_text;
  OperationResult result = client_->tree("/", &tree_text);
  if (!result.ok) {
    showResult(result);
    QString current_path = QString::fromStdString(client_->currentPath());
    auto *root = new QTreeWidgetItem({current_path});
    root->setData(0, Qt::UserRole, current_path);
    root->setData(0, Qt::UserRole + 1, true);
    tree_->addTopLevelItem(root);
    tree_->expandAll();
    return;
  }

  QStringList lines = QString::fromStdString(tree_text).split('\n', Qt::SkipEmptyParts);
  QVector<QTreeWidgetItem *> parents;
  QVector<QString> parent_paths;

  for (const QString &raw_line : lines) {
    int depth = treeLineDepth(raw_line);
    QString display_name = treeLineName(raw_line);
    if (display_name.isEmpty()) {
      continue;
    }

    bool permission_denied = display_name == "[permission denied]";
    bool is_dir = display_name == "/" || display_name.endsWith('/');
    QString clean_name = cleanTreeNodeName(display_name);
    QString path;
    if (permission_denied) {
      path = "";
    } else if (depth == 0 || clean_name == "/") {
      path = "/";
      clean_name = "/";
      is_dir = true;
    } else {
      QString base = depth - 1 < parent_paths.size() ? parent_paths[depth - 1] : "/";
      path = joinPath(base, clean_name);
    }

    auto *item = new QTreeWidgetItem({display_name});
    item->setData(0, Qt::UserRole, path);
    item->setData(0, Qt::UserRole + 1, is_dir);
    if (permission_denied) {
      item->setDisabled(true);
    }

    if (depth == 0 || parents.empty()) {
      tree_->addTopLevelItem(item);
    } else {
      int parent_index = depth - 1;
      if (parent_index >= 0 && parent_index < parents.size() && parents[parent_index] != nullptr) {
        parents[parent_index]->addChild(item);
      } else {
        tree_->addTopLevelItem(item);
      }
    }

    if (parents.size() <= depth) {
      parents.resize(depth + 1);
      parent_paths.resize(depth + 1);
    }
    parents[depth] = item;
    parent_paths[depth] = path;
    parents.resize(depth + 1);
    parent_paths.resize(depth + 1);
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
  appendLine(&text, "名称", QString::fromStdString(info.name));
  appendLine(&text, "类型", QString::fromStdString(info.type));
  appendLine(&text, "inode", QString::number(info.inode));
  appendLine(&text, "所有者", QString::fromStdString(info.owner));
  appendLine(&text, "用户组", QString::fromStdString(info.group));
  appendLine(&text, "权限", modeText(info.mode));
  appendLine(&text, "大小", QString::number(info.size));
  appendLine(&text, "链接数", QString::number(info.link_count));
  appendLine(&text, "直接块", joinNumbers(info.direct_blocks));
  appendLine(&text, "一级索引块", QString::number(info.single_index));
  appendLine(&text, "一级索引数据块", joinNumbers(info.single_data_blocks));
  appendLine(&text, "二级索引块", QString::number(info.double_index));
  appendLine(&text, "二级索引表块", joinNumbers(info.double_index_blocks));
  appendLine(&text, "二级索引数据块", joinNumbers(info.double_data_blocks));
  appendLine(&text, "三级索引块", QString::number(info.triple_index));
  appendLine(&text, "三级索引表块", joinNumbers(info.triple_index_blocks));
  appendLine(&text, "三级索引数据块", joinNumbers(info.triple_data_blocks));

  VolumeUsageInfo usage;
  if (client_->diskUsage(&usage).ok) {
    text += "\n[空间统计]\n";
    appendLine(&text, "数据块 已用/空闲",
               QString("%1 / %2").arg(usage.used_blocks).arg(usage.free_blocks));
    appendLine(&text, "inode 已用/空闲",
               QString("%1 / %2").arg(usage.used_inodes).arg(usage.free_inodes));
    appendLine(&text, "块大小", QString::number(usage.block_size));
    appendLine(&text, "最大文件大小", QString::number(usage.max_file_size));
  }

  std::vector<OpenFileInfo> open_files;
  if (client_->openFiles(&open_files).ok) {
    text += "\n[打开文件表]\n";
    if (open_files.empty()) {
      text += "（无）\n";
    } else {
      for (const auto &file : open_files) {
        text += QString("inode=%1 模式=%2\n").arg(file.inode).arg(openModeText(file.mode));
      }
    }
  }

  details_->setText(text);
}

void MainWindow::showResult(const OperationResult &result) {
  QString line = QString("[%1] %2").arg(result.ok ? "成功" : "失败",
                                        QString::fromStdString(result.message));
  statusBar()->showMessage(line, 5000);
  messages_->append(line);
  if (!result.ok) {
    QMessageBox::warning(this, "操作失败", QString::fromStdString(result.message));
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
  QDialog dialog(const_cast<MainWindow *>(this));
  dialog.setWindowTitle(title);
  auto *input = new QLineEdit(value);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  setDialogButtonsChinese(buttons);
  auto *form = new QFormLayout;
  form->addRow(label, input);
  auto *layout = new QVBoxLayout;
  layout->addLayout(form);
  layout->addWidget(buttons);
  dialog.setLayout(layout);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  return dialog.exec() == QDialog::Accepted ? input->text() : QString();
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
