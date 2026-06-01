#ifndef COMMAND_SHELL_H
#define COMMAND_SHELL_H

#include <string>

class CommandShell {
 public:
  void showHelp() const;
  void run();

 private:
  bool executeLine(const std::string &line);
  void showPrompt() const;
  static std::string trimLeft(std::string value);
  static bool parseNonNegative(const std::string &value, int *result);
};

#endif
