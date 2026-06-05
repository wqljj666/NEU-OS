#include "session.h"

Session &Session::instance() {
  static Session session;
  return session;
}

void Session::reset(int root_inode, int user_table_inode) {
  current_directory_ = root_inode;
  open_files_.clear();
  if (user_table_inode > 0) {
    open_files_[user_table_inode] = OPEN_READ | OPEN_WRITE;
  }
}

int Session::currentDirectory() const { return current_directory_; }

void Session::setCurrentDirectory(int inode_id) { current_directory_ = inode_id; }

bool Session::isOpen(int inode_id) const { return open_files_.count(inode_id) > 0; }

bool Session::canRead(int inode_id) const {
  auto it = open_files_.find(inode_id);
  return it != open_files_.end() && (it->second & OPEN_READ);
}

bool Session::canWrite(int inode_id) const {
  auto it = open_files_.find(inode_id);
  return it != open_files_.end() && (it->second & OPEN_WRITE);
}

void Session::openFile(int inode_id, int mode) { open_files_[inode_id] = mode; }

void Session::closeFile(int inode_id) { open_files_.erase(inode_id); }

std::vector<OpenFileInfo> Session::openFiles() const {
  std::vector<OpenFileInfo> files;
  files.reserve(open_files_.size());
  for (const auto &entry : open_files_) {
    files.push_back({entry.first, entry.second});
  }
  return files;
}

const userEntry &Session::currentUser() const { return current_user_; }

void Session::setCurrentUser(const userEntry &user) { current_user_ = user; }
