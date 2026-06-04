#ifndef USER_COMPAT_H
#define USER_COMPAT_H

#include "fs_types.h"

bool Validate(const char *owner, const char *worker);
bool UserAdd(const char *name, const char *passwd, const char *parent);
bool UserDel(const char *name);
bool UserPasswd(const char *name, const char *passwd);
bool ShowUsers();
bool GroupAdd(const char *name);
bool UserModGroup(const char *user, const char *group);
bool ShowGroups();
bool UserInGroup(const char *user, const char *group);
const char *GetOwnerName(int index);
const char *GetGroupName(int index);
void SetGroupName(int index, const char *group);
const userEntry *GetCurrentUser();
bool Exist(const char *name);
bool LogIn(const char *name = nullptr, const char *passwd = nullptr);

#endif
