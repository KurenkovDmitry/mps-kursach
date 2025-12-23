#ifndef UI_CONTROLLER_H
#define UI_CONTROLLER_H

#include "buttons.h"
#include "display_manager.h"
#include "project.h"
#include "sequencer.h"

enum class UiState {
  PoweredOff,
  Splash,
  ProjectList,
  Rename,
  ConfirmDelete,
  ProjectEdit,
  PlaybackMenu,
};

class UiController {
 public:
  UiController();

  void begin(DisplayManager* display,
             ButtonManager* buttons,
             ProjectStorage* storage,
             Sequencer* sequencer);

  void tick();

 private:
  void switchState(UiState next);
  void markDirty();

  void updateSplash();
  void updateProjectList();
  void updateRename();
  void updateConfirmDelete();
  void updateProjectEdit();
  void updatePlaybackMenu();
  void animatePowerOn();
  void animatePowerOff();

  void render();
  void renderSplash();
  void renderProjectList();
  void renderRename();
  void renderConfirmDelete();
  void renderProjectEdit();
  void renderPlaybackMenu();
  void renderGrid();
  void renderPoweredOff();

  void saveProjects();

  DisplayManager* display_;
  ButtonManager* buttons_;
  ProjectStorage* storage_;
  Sequencer* sequencer_;

  UiState state_;
  bool needsRedraw_;
  unsigned long splashStartMs_;

  uint8_t selectedProject_;
  uint8_t listOffset_;

  // Rename state
  char renameBuffer_[kProjectNameLength + 1];
  uint8_t renameCursor_;

  // Grid cursor
  uint8_t cursorRow_;
  uint8_t cursorColumn_;

  uint8_t lastPlaybackStep_;

  bool pendingSave_;
  bool openAfterRename_;
};

#endif  // UI_CONTROLLER_H
