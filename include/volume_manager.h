#ifndef VOLUME_MANAGER_H
#define VOLUME_MANAGER_H

class VolumeManager {
 public:
  static VolumeManager &instance();

  bool format(const char *file_name);
  bool open(const char *file_name);
  bool close();
  void showUsage() const;

 private:
  VolumeManager() = default;

  bool isCompatible() const;
  void initializeSuperBlock();
  void initializeSystemFiles();
  void initializeDefaultUsers();
};

#endif
