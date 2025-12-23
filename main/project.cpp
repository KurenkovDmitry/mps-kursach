#include "project.h"

#include <Arduino.h>
#include <string.h>

#include "config.h"

void Project::clear() {
  memset(name, 0, sizeof(name));
  strncpy(name, "Project", sizeof(name) - 1);
  memset(steps, 0, sizeof(steps));
  tempoBpm = kDefaultTempoBpm;
}

bool Project::noteActive(uint8_t row, uint8_t column) const {
  if (row >= kNoteRows || column >= kNoteColumns) {
    return false;
  }
  return (steps[column] >> row) & 0x01;
}

void Project::setNote(uint8_t row, uint8_t column, bool active) {
  if (row >= kNoteRows || column >= kNoteColumns) {
    return;
  }
  uint8_t mask = static_cast<uint8_t>(1 << row);
  if (active) {
    steps[column] |= mask;
  } else {
    steps[column] &= ~mask;
  }
}

void Project::toggleNote(uint8_t row, uint8_t column) {
  if (row >= kNoteRows || column >= kNoteColumns) {
    return;
  }
  steps[column] ^= static_cast<uint8_t>(1 << row);
}

ProjectStorage::ProjectStorage() : projectCount_(0) {
  for (auto& project : projects_) {
    project.clear();
  }
}

void ProjectStorage::begin() {
  load();
  ensureDefaultProject();
}

void ProjectStorage::load() {
  uint16_t magic;
  EEPROM.get(kEepromMagicAddress, magic);
  if (magic != kEepromMagic) {
    projectCount_ = 0;
    return;
  }
  uint8_t count;
  EEPROM.get(kEepromMagicAddress + 2, count);
  if (count > kMaxProjects) {
    count = kMaxProjects;
  }
  projectCount_ = count;

  int address = kEepromMagicAddress + kEepromHeaderSize;
  for (uint8_t i = 0; i < projectCount_; ++i) {
    EEPROM.get(address, projects_[i]);
    address += sizeof(Project);
  }
}

void ProjectStorage::save() const {
  EEPROM.put(kEepromMagicAddress, kEepromMagic);
  EEPROM.put(kEepromMagicAddress + 2, projectCount_);
  int address = kEepromMagicAddress + kEepromHeaderSize;
  for (uint8_t i = 0; i < projectCount_; ++i) {
    EEPROM.put(address, projects_[i]);
    address += sizeof(Project);
  }
}

uint8_t ProjectStorage::count() const {
  return projectCount_;
}

bool ProjectStorage::empty() const {
  return projectCount_ == 0;
}

bool ProjectStorage::full() const {
  return projectCount_ >= kMaxProjects;
}

Project& ProjectStorage::at(uint8_t index) {
  if (projectCount_ == 0) {
    return projects_[0];
  }
  if (index >= projectCount_) {
    index = projectCount_ - 1;
  }
  return projects_[index];
}

const Project& ProjectStorage::at(uint8_t index) const {
  if (projectCount_ == 0) {
    return projects_[0];
  }
  if (index >= projectCount_) {
    index = projectCount_ - 1;
  }
  return projects_[index];
}

uint8_t ProjectStorage::createProject(const char* name) {
  if (full()) {
    return projectCount_;
  }
  Project& project = projects_[projectCount_];
  project.clear();
  if (name && name[0] != '\0') {
    strncpy(project.name, name, sizeof(project.name) - 1);
  } else {
    snprintf(project.name, sizeof(project.name), "Project %u", projectCount_ + 1);
  }
  ++projectCount_;
  return projectCount_ - 1;
}

void ProjectStorage::deleteProject(uint8_t index) {
  if (projectCount_ == 0 || index >= projectCount_) {
    return;
  }
  for (uint8_t i = index; i + 1 < projectCount_; ++i) {
    projects_[i] = projects_[i + 1];
  }
  --projectCount_;
  if (projectCount_ == 0) {
    ensureDefaultProject();
  }
}

void ProjectStorage::renameProject(uint8_t index, const char* name) {
  if (index >= projectCount_) {
    return;
  }
  Project& project = projects_[index];
  memset(project.name, 0, sizeof(project.name));
  if (name && name[0] != '\0') {
    strncpy(project.name, name, sizeof(project.name) - 1);
  }
  if (project.name[0] == '\0') {
    strncpy(project.name, "Project", sizeof(project.name) - 1);
  }
}

void ProjectStorage::ensureDefaultProject() {
  if (projectCount_ == 0) {
    createProject("Demo");
    save();
  }
}
