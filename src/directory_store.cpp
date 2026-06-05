#include <string.h>
#include "directory_store.h"
#include "file_store.h"
#include "virtual_disk.h"

DirectoryStore &DirectoryStore::instance() {
  static DirectoryStore store;
  return store;
}

int DirectoryStore::entryCount(int directory_inode) const {
  if (directory_inode <= 0 || VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE) {
    return 0;
  }
  return VirtualDisk::instance().inodeAt(directory_inode)->length /
         static_cast<int>(sizeof(dirEntry));
}

bool DirectoryStore::read(int directory_inode, int entry_index, dirEntry *entry) const {
  if (directory_inode <= 0 || entry_index < 0 || entry == nullptr) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int byte_pos = entry_index * static_cast<int>(sizeof(dirEntry));
  if (n->type != DIR_TYPE || byte_pos + static_cast<int>(sizeof(dirEntry)) > n->length) {
    return false;
  }

  memset(entry, 0, sizeof(dirEntry));
  return FileStore::instance().rawRead(directory_inode, byte_pos, sizeof(dirEntry),
                                       reinterpret_cast<char *>(entry)) == sizeof(dirEntry);
}

int DirectoryStore::find(int directory_inode, const char *name, int *entry_index) const {
  if (name == nullptr) {
    return -1;
  }

  int entries = entryCount(directory_inode);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (read(directory_inode, i, &entry) && entry.file_id > 0 &&
        strcmp(entry.file_name, name) == 0) {
      if (entry_index != nullptr) {
        *entry_index = i;
      }
      return entry.file_id;
    }
  }
  return -1;
}

std::string DirectoryStore::nameForInode(int directory_inode, int inode_id) const {
  int entries = entryCount(directory_inode);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (read(directory_inode, i, &entry) && entry.file_id == inode_id) {
      return entry.file_name;
    }
  }
  return "";
}

dirEntry DirectoryStore::makeEntry(int inode_id, const char *name) const {
  dirEntry entry{};
  entry.file_id = inode_id;
  if (name != nullptr) {
    strncpy(entry.file_name, name, MAX_NAME_LENGTH - 1);
  }
  return entry;
}

bool DirectoryStore::write(int directory_inode, int entry_index, const dirEntry &entry) {
  if (directory_inode <= 0 ||
      VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE || entry_index < 0 ||
      entry_index >= entryCount(directory_inode)) {
    return false;
  }
  return FileStore::instance().rawWrite(directory_inode,
                                        entry_index * static_cast<int>(sizeof(dirEntry)),
                                        sizeof(dirEntry), reinterpret_cast<const char *>(&entry)) ==
         sizeof(dirEntry);
}

bool DirectoryStore::insert(int directory_inode, const dirEntry &entry, int *entry_index) {
  if (directory_inode <= 0 || VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int entries = entryCount(directory_inode);

  for (int i = 0; i < entries; ++i) {
    dirEntry current;
    if (read(directory_inode, i, &current) && current.file_id <= 0) {
      if (!write(directory_inode, i, entry)) {
        return false;
      }
      if (entry_index != nullptr) {
        *entry_index = i;
      }
      return true;
    }
  }

  if (FileStore::instance().rawWrite(directory_inode, n->length, sizeof(dirEntry),
                                     reinterpret_cast<const char *>(&entry)) != sizeof(dirEntry)) {
    return false;
  }
  if (entry_index != nullptr) {
    *entry_index = entries;
  }
  return true;
}

void DirectoryStore::trimEmptyTail(int directory_inode) {
  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int entries = entryCount(directory_inode);
  while (entries > 0) {
    dirEntry entry;
    if (!read(directory_inode, entries - 1, &entry) || entry.file_id > 0) {
      break;
    }
    --entries;
  }

  int length = entries * static_cast<int>(sizeof(dirEntry));
  if (length != n->length) {
    FileStore::instance().truncate(directory_inode, length);
  }
}

bool DirectoryStore::clear(int directory_inode, int entry_index) {
  if (!write(directory_inode, entry_index, makeEntry(-1, ""))) {
    return false;
  }
  trimEmptyTail(directory_inode);
  return true;
}
