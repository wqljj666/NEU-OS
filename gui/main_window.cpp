#include "main_window.h"
#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QStringList>
#include <QSplitter>
#include <QTableWidget>
#include <QTextEdit>
#include <QToolBar>
#include <QTreeWidgetItem>
#include <QTreeWidget>
#include <QVBoxLayout>
#include "client/filesystem_client.h"

namespace {

QString modeText(int mode) { return QString("%1").arg(mode, 3, 8, QChar('0')); }

QString modeName(int mode) {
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
  resize(1180, 760);

  auto *toolbar = addToolBar("操作");
  toolbar->setMovable(false);
  auto addActionButton = [toolbar](const QString &text, const std::function<void()> &callback) {
    QAction *action = toolbar->addAction(text);
    QObject::connect(action, &QAction::triggered, callback);
  };

  addActionButton("返回上级", [this]() {
    showResult(client_->changeDirectory(".."));
    refreshAll();
  });
  addActionButton("刷新", [this]() { refreshAll(); });
  toolbar->addSeparator();
  addActionButton("创建文件", [this]() {
    QString path = promptText("创建文件", "文件路径");
    if (!path.isEmpty()) {
      showResult(client_->createFile(path.toStdString(), ""));
      refreshAll();
    }
  });
  addActionButton("创建并写入", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("创建文件并写入内容");
    auto *path = new QLineEdit(selectedPath());
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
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
  addActionButton("创建目录", [this]() {
    QString path = promptText("创建目录", "目录路径");
    if (!path.isEmpty()) {
      showResult(client_->createDirectory(path.toStdString()));
      refreshAll();
    }
  });
  addActionButton("删除文件", [this]() {
    QString path = selectedPath();
    if (!path.isEmpty() && QMessageBox::question(this, "删除文件", "确认删除 " + path + "?") ==
                               QMessageBox::Yes) {
      showResult(client_->deleteFile(path.toStdString()));
      refreshAll();
    }
  });
  addActionButton("删除目录", [this]() {
    QString path = selectedPath();
    if (!path.isEmpty() && QMessageBox::question(this, "递归删除目录", "确认递归删除 " + path + "?") ==
                               QMessageBox::Yes) {
      showResult(client_->deleteDirectory(path.toStdString()));
      refreshAll();
    }
  });
  toolbar->addSeparator();
  addActionButton("打开", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("打开文件", "文件路径");
    }
    if (path.isEmpty()) {
      return;
    }
    QStringList modes = {"rw", "r", "w", "a"};
    bool ok = false;
    QString mode = QInputDialog::getItem(this, "打开模式", "模式", modes, 0, false, &ok);
    if (ok) {
      showResult(client_->openFile(path.toStdString(), mode.toStdString()));
      refreshAll();
    }
  });
  addActionButton("关闭", [this]() {
    withPath("关闭文件", "文件路径", [this](const std::string &path) {
      return client_->closeFile(path);
    });
  });
  addActionButton("查看内容", [this]() {
    QString path = selectedPath();
    if (path.isEmpty()) {
      path = promptText("查看文件", "文件路径");
    }
    std::string content;
    OperationResult r = client_->readFile(path.toStdString(), &content);
    showResult(r);
    if (r.ok) {
      QDialog dialog(this);
      dialog.setWindowTitle("文件内容 - " + path);
      auto *text = new QTextEdit(QString::fromStdString(content));
      text->setReadOnly(true);
      auto *layout = new QVBoxLayout;
      layout->addWidget(text);
      dialog.setLayout(layout);
      dialog.resize(640, 420);
      dialog.exec();
    }
  });
  addActionButton("写入", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("写入文件");
    auto *path = new QLineEdit(selectedPath());
    auto *position = new QLineEdit("0");
    auto *content = new QTextEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("文件路径", path);
    form->addRow("偏移", position);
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
  });
  addActionButton("追加", [this]() {
    QString path = selectedPath();
    QString content = promptText("追加内容", "内容");
    if (!path.isEmpty() && !content.isNull()) {
      showResult(client_->appendFile(path.toStdString(), content.toStdString()));
      refreshAll();
    }
  });
  toolbar->addSeparator();
  addActionButton("重命名", [this]() {
    QString source = selectedPath();
    QString destination = promptText("重命名", "目标路径", source);
    if (!source.isEmpty() && !destination.isEmpty()) {
      showResult(client_->rename(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  addActionButton("复制", [this]() {
    QString source = selectedPath();
    QString destination = promptText("复制", "目标目录", client_->currentPath().c_str());
    if (!source.isEmpty() && !destination.isEmpty()) {
      showResult(client_->copy(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  addActionButton("移动", [this]() {
    QString source = selectedPath();
    QString destination = promptText("移动", "目标目录", client_->currentPath().c_str());
    if (!source.isEmpty() && !destination.isEmpty()) {
      showResult(client_->move(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  addActionButton("硬链接", [this]() {
    QString source = selectedPath();
    QString destination = promptText("硬链接", "链接路径");
    if (!source.isEmpty() && !destination.isEmpty()) {
      showResult(client_->link(source.toStdString(), destination.toStdString()));
      refreshAll();
    }
  });
  toolbar->addSeparator();
  addActionButton("chmod", [this]() {
    QString path = selectedPath();
    bool ok = false;
    QString text = QInputDialog::getText(this, "chmod", "八进制权限", QLineEdit::Normal, "600", &ok);
    if (ok && !path.isEmpty()) {
      showResult(client_->chmod(path.toStdString(), text.toInt(nullptr, 8)));
      refreshAll();
    }
  });
  addActionButton("chgrp", [this]() {
    QString path = selectedPath();
    QString group = promptText("chgrp", "用户组");
    if (!path.isEmpty() && !group.isEmpty()) {
      showResult(client_->chgrp(path.toStdString(), group.toStdString()));
      refreshAll();
    }
  });
  addActionButton("用户/组", [this]() {
    std::vector<UserInfo> users;
    std::vector<GroupInfo> groups;
    client_->listUsers(&users);
    client_->listGroups(&groups);
    QString text = "用户:\n";
    for (const auto &user : users) {
      text += QString("  %1 parent=%2\n").arg(QString::fromStdString(user.name),
                                             QString::fromStdString(user.parent));
    }
    text += "\n用户组:\n";
    for (const auto &group : groups) {
      QString user_text = group.user.empty() ? "" : "user=" + QString::fromStdString(group.user);
      text += QString("  %1 %2\n").arg(QString::fromStdString(group.name),
                                      user_text);
    }
    QMessageBox::information(this, "用户与用户组", text);
  });
  addActionButton("添加用户", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("添加用户");
    auto *name = new QLineEdit;
    auto *password = new QLineEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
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
    }
  });
  addActionButton("删除用户", [this]() {
    QString user = promptText("删除用户", "用户名");
    if (!user.isEmpty()) {
      showResult(client_->deleteUser(user.toStdString()));
    }
  });
  addActionButton("添加组", [this]() {
    QString group = promptText("添加用户组", "组名");
    if (!group.isEmpty()) {
      showResult(client_->addGroup(group.toStdString()));
    }
  });
  addActionButton("加入组", [this]() {
    QDialog dialog(this);
    dialog.setWindowTitle("将用户加入组");
    auto *user = new QLineEdit;
    auto *group = new QLineEdit;
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *form = new QFormLayout;
    form->addRow("用户名", user);
    form->addRow("组名", group);
    auto *layout = new QVBoxLayout;
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.setLayout(layout);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
      showResult(client_->addUserToGroup(user->text().toStdString(), group->text().toStdString()));
    }
  });

  auto *top = new QWidget;
  auto *top_layout = new QHBoxLayout;
  user_label_ = new QLabel;
  group_label_ = new QLabel;
  path_edit_ = new QLineEdit;
  auto *go = new QPushButton("转到");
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
  tree_->setHeaderLabel("目录");
  table_ = new QTableWidget;
  table_->setColumnCount(8);
  table_->setHorizontalHeaderLabels({"名称", "类型", "大小", "owner", "group", "mode", "inode", "link"});
  table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);

  details_ = new QTextEdit;
  details_->setReadOnly(true);
  messages_ = new QTextEdit;
  messages_->setReadOnly(true);
  messages_->setMaximumHeight(110);

  auto *splitter = new QSplitter;
  splitter->addWidget(tree_);
  splitter->addWidget(table_);
  splitter->addWidget(details_);
  splitter->setStretchFactor(1, 3);

  auto *central = new QWidget;
  auto *layout = new QVBoxLayout;
  layout->addWidget(top);
  layout->addWidget(splitter, 1);
  layout->addWidget(messages_);
  central->setLayout(layout);
  setCentralWidget(central);

  connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
    if (row < 0) {
      return;
    }
    QString type = table_->item(row, 1)->text();
    QString path = selectedPath();
    if (type == "DIRE") {
      showResult(client_->changeDirectory(path.toStdString()));
      refreshAll();
    } else {
      refreshStat(path);
    }
  });
  connect(table_, &QTableWidget::itemSelectionChanged, this, [this]() {
    QString path = selectedPath();
    if (!path.isEmpty()) {
      refreshStat(path);
    }
  });
}

void MainWindow::refreshAll() {
  refreshStatus();
  refreshDirectory();
  refreshTree();
}

void MainWindow::refreshStatus() {
  user_label_->setText("用户: " + QString::fromStdString(client_->currentUser()));
  group_label_->setText("组: " + QString::fromStdString(client_->currentGroup()));
  path_edit_->setText(QString::fromStdString(client_->currentPath()));
}

void MainWindow::refreshDirectory() {
  std::vector<DirectoryEntryInfo> entries;
  OperationResult r = client_->listDirectory(&entries);
  if (!r.ok) {
    showResult(r);
  }

  table_->setRowCount(static_cast<int>(entries.size()));
  for (int row = 0; row < static_cast<int>(entries.size()); ++row) {
    const DirectoryEntryInfo &entry = entries[static_cast<size_t>(row)];
    QStringList values = {
        QString::fromStdString(entry.name),
        QString::fromStdString(entry.type),
        QString::number(entry.size),
        QString::fromStdString(entry.owner),
        QString::fromStdString(entry.group),
        modeText(entry.mode),
        QString::number(entry.inode),
        QString::number(entry.link_count),
    };
    for (int col = 0; col < values.size(); ++col) {
      table_->setItem(row, col, new QTableWidgetItem(values[col]));
    }
  }
}

void MainWindow::refreshTree() {
  tree_->clear();
  auto *root = new QTreeWidgetItem({QString::fromStdString(client_->currentPath())});
  tree_->addTopLevelItem(root);
  for (int row = 0; row < table_->rowCount(); ++row) {
    if (table_->item(row, 1)->text() == "DIRE") {
      root->addChild(new QTreeWidgetItem({table_->item(row, 0)->text()}));
    }
  }
  tree_->expandAll();
}

void MainWindow::refreshStat(const QString &path) {
  FileInfo info;
  OperationResult r = client_->stat(path.toStdString(), &info);
  if (!r.ok) {
    showResult(r);
    return;
  }

  QString text;
  text += QString("name: %1\n").arg(QString::fromStdString(info.name));
  text += QString("type: %1\n").arg(QString::fromStdString(info.type));
  text += QString("inode: %1\n").arg(info.inode);
  text += QString("owner: %1\n").arg(QString::fromStdString(info.owner));
  text += QString("group: %1\n").arg(QString::fromStdString(info.group));
  text += QString("mode: %1\n").arg(modeText(info.mode));
  text += QString("size: %1\n").arg(info.size);
  text += QString("link: %1\n").arg(info.link_count);
  text += "direct: ";
  for (int block : info.direct_blocks) {
    text += QString::number(block) + " ";
  }
  text += QString("\nsecond: %1\n").arg(info.second_index);
  if (!info.second_data_blocks.empty()) {
    text += "second_data: ";
    for (int block : info.second_data_blocks) {
      text += QString::number(block) + " ";
    }
    text += "\n";
  }

  VolumeUsageInfo usage;
  if (client_->diskUsage(&usage).ok) {
    text += QString("\nblocks used/free: %1/%2\n").arg(usage.used_blocks).arg(usage.free_blocks);
    text += QString("inodes used/free: %1/%2\n").arg(usage.used_inodes).arg(usage.free_inodes);
  }

  std::vector<OpenFileInfo> open_files;
  if (client_->openFiles(&open_files).ok) {
    text += "\nopen files:\n";
    for (const OpenFileInfo &file : open_files) {
      text += QString("inode=%1 mode=%2\n").arg(file.inode).arg(modeName(file.mode));
    }
  }
  details_->setText(text);
}

void MainWindow::showResult(const OperationResult &result) {
  QString line =
      QString("[%1] %2").arg(result.ok ? QString("OK") : QString("FAIL"),
                             QString::fromStdString(result.message));
  statusBar()->showMessage(line, 4000);
  messages_->append(line);
  if (!result.ok) {
    QMessageBox::warning(this, "操作失败", QString::fromStdString(result.message));
  }
}

QString MainWindow::selectedPath() const {
  QList<QTableWidgetItem *> selection = table_->selectedItems();
  if (selection.empty()) {
    return "";
  }
  int row = selection.first()->row();
  QString name = table_->item(row, 0)->text();
  QString base = QString::fromStdString(client_->currentPath());
  if (base == "/") {
    return "/" + name;
  }
  return base + "/" + name;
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
    path = promptText(title, label);
  }
  if (!path.isEmpty()) {
    showResult(action(path.toStdString()));
    refreshAll();
  }
}
