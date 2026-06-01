#ifndef LOGGING_H
#define LOGGING_H

#include <stdio.h>

bool IsLogEnabled();
void SetLogEnabled(bool enabled);
bool ToggleLog();

#define LOG(fmt, ...)                    \
  if (IsLogEnabled()) {                  \
    fprintf(stderr, fmt, ##__VA_ARGS__); \
  }

#endif
