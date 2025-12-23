#ifndef PROJECT_H
#define PROJECT_H

#include <EEPROM.h>

#include "config.h"

struct Project {
  char name[kProjectNameLength + 1];
  uint8_t steps[kNoteColumns];  // bitmask of rows per column
  uint16_t tempoBpm;

  void clear();
  bool noteActive(uint8_t row, uint8_t column) const;
  void setNote(uint8_t row, uint8_t column, bool active);
  void toggleNote(uint8_t row, uint8_t column);
};

class ProjectStorage {
 public:
  ProjectStorage();

  void begin();
  void load();
  void save() const;

  uint8_t count() const;
  bool empty() const;
  bool full() const;

  Project& at(uint8_t index);
  const Project& at(uint8_t index) const;

  uint8_t createProject(const char* name);
  void deleteProject(uint8_t index);
  void renameProject(uint8_t index, const char* name);

 private:
  void ensureDefaultProject();

  Project projects_[kMaxProjects];
  uint8_t projectCount_;
};

#endif  // PROJECT_H
