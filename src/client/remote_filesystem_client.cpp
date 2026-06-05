#include "client/remote_filesystem_client.h"
#include <utility>

RemoteFileSystemClient::RemoteFileSystemClient(std::string endpoint)
    : endpoint_(std::move(endpoint)) {}

OperationResult RemoteFileSystemClient::unavailable() const {
  return {false, "Remote client is reserved for a later version: " + endpoint_};
}

OperationResult RemoteFileSystemClient::mount(bool) { return unavailable(); }
OperationResult RemoteFileSystemClient::formatVolume() { return unavailable(); }
OperationResult RemoteFileSystemClient::close() { return unavailable(); }
OperationResult RemoteFileSystemClient::login(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::changePassword(const std::string &, const std::string &) {
  return unavailable();
}
std::string RemoteFileSystemClient::currentUser() const { return ""; }
std::string RemoteFileSystemClient::currentGroup() const { return ""; }
std::string RemoteFileSystemClient::currentPath() const { return ""; }
OperationResult RemoteFileSystemClient::changeDirectory(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::createDirectory(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::createFile(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::deleteFile(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::deleteDirectory(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::rename(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::copy(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::move(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::link(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::loadLocalFile(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::openFile(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::closeFile(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::readFile(const std::string &, std::string *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::writeFile(const std::string &, int, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::appendFile(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::chmod(const std::string &, int) { return unavailable(); }
OperationResult RemoteFileSystemClient::chgrp(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::listDirectory(std::vector<DirectoryEntryInfo> *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::stat(const std::string &, FileInfo *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::tree(const std::string &, std::string *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::diskUsage(VolumeUsageInfo *) { return unavailable(); }
OperationResult RemoteFileSystemClient::openFiles(std::vector<OpenFileInfo> *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::listUsers(std::vector<UserInfo> *) { return unavailable(); }
OperationResult RemoteFileSystemClient::addUser(const std::string &, const std::string &) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::deleteUser(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::listGroups(std::vector<GroupInfo> *) {
  return unavailable();
}
OperationResult RemoteFileSystemClient::addGroup(const std::string &) { return unavailable(); }
OperationResult RemoteFileSystemClient::addUserToGroup(const std::string &, const std::string &) {
  return unavailable();
}
bool RemoteFileSystemClient::logEnabled() const { return false; }
OperationResult RemoteFileSystemClient::toggleLog() { return unavailable(); }
