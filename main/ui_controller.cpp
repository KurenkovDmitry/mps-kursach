#include "ui_controller.h"

#include <Arduino.h>
#include <avr/wdt.h>
#include <string.h>

namespace {
constexpr uint8_t kItemsPerPage = 6;
constexpr int16_t kPianoWidth = 28;
constexpr int16_t kGridOriginX = kPianoWidth + 4;
constexpr int16_t kGridOriginY = 16;
constexpr int16_t kCellWidth = 12;
constexpr int16_t kCellHeight = 6;
constexpr int16_t kGridWidth = kCellWidth * kNoteColumns;
constexpr int16_t kGridHeight = kCellHeight * kNoteRows;
const char* kNoteNames[kNoteRows] = {"C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"};
const char kRenameAlphabet[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";

// Rotate through the limited alphabet used for project names.
char cycleChar(char current, int8_t direction) {
  size_t len = strlen(kRenameAlphabet);
  size_t index = 0;
  for (size_t i = 0; i < len; ++i) {
    if (kRenameAlphabet[i] == current) {
      index = i;
      break;
    }
  }
  int32_t next = static_cast<int32_t>(index) + direction;
  while (next < 0) next += len;
  next %= static_cast<int32_t>(len);
  return kRenameAlphabet[next];
}

void trimTrailingSpaces(char* buffer) {
  for (int i = strlen(buffer) - 1; i >= 0; --i) {
    if (buffer[i] == ' ') {
      buffer[i] = '\0';
    } else {
      break;
    }
  }
}

void ensureNameNotEmpty(char* buffer) {
  if (buffer[0] == '\0') {
    strncpy(buffer, "Project", kProjectNameLength);
    buffer[kProjectNameLength] = '\0';
  }
}

}  // namespace

UiController::UiController()
    : display_(nullptr),
      buttons_(nullptr),
      storage_(nullptr),
      sequencer_(nullptr),
      state_(UiState::PoweredOff),
      needsRedraw_(false),
      splashStartMs_(0),
      selectedProject_(0),
      listOffset_(0),
      renameCursor_(0),
      cursorRow_(0),
      cursorColumn_(0),
      lastPlaybackStep_(0),
      pendingSave_(false),
      openAfterRename_(false) {
  memset(renameBuffer_, 0, sizeof(renameBuffer_));
}

void UiController::begin(DisplayManager* display,
                         ButtonManager* buttons,
                         ProjectStorage* storage,
                         Sequencer* sequencer) {
  display_ = display;
  buttons_ = buttons;
  storage_ = storage;
  sequencer_ = sequencer;
  splashStartMs_ = millis();
  state_ = UiState::PoweredOff;
  needsRedraw_ = false;
  selectedProject_ = 0;
  listOffset_ = 0;
  cursorRow_ = 0;
  cursorColumn_ = 0;
  lastPlaybackStep_ = 0;
  display_->clearAll();
  display_->flush();
  display_->setPower(false);
}

void UiController::tick() {
  if (!display_ || !buttons_ || !storage_ || !sequencer_) {
    return;
  }
  buttons_->update();
  unsigned long now = millis();

  if (buttons_->wasPressed(ButtonId::Power)) {
    if (state_ == UiState::PoweredOff) {
      animatePowerOn();
      switchState(UiState::Splash);
    } else {
      animatePowerOff();
      switchState(UiState::PoweredOff);
    }
    return;
  }

  if (state_ == UiState::PoweredOff) {
    return;
  }

  switch (state_) {
    case UiState::Splash:
      updateSplash();
      break;
    case UiState::ProjectList:
      updateProjectList();
      break;
    case UiState::Rename:
      updateRename();
      break;
    case UiState::ConfirmDelete:
      updateConfirmDelete();
      break;
    case UiState::ProjectEdit:
      updateProjectEdit();
      break;
    case UiState::PlaybackMenu:
      updatePlaybackMenu();
      break;
  }

  sequencer_->update(now);

  if (sequencer_->state() == PlayState::Playing) {
    uint8_t step = sequencer_->currentStep();
    if (step != lastPlaybackStep_) {
      lastPlaybackStep_ = step;
      markDirty();
    }
  }

  if (needsRedraw_) {
    render();
  }
}

void UiController::switchState(UiState next) {
  UiState previous = state_;
  if ((next == UiState::ProjectList || next == UiState::ProjectEdit ||
       next == UiState::PlaybackMenu || next == UiState::PoweredOff) &&
      pendingSave_) {
    saveProjects();
  }
  if (previous == UiState::PlaybackMenu && next != UiState::PlaybackMenu) {
    sequencer_->stop();
  }
  if (next == UiState::PoweredOff ||
      (next != UiState::PlaybackMenu && next != UiState::ProjectEdit)) {
    sequencer_->stop();
  }

  state_ = next;
  needsRedraw_ = next != UiState::PoweredOff;

  if (next == UiState::PoweredOff) {
    openAfterRename_ = false;
    return;
  }
  if (next == UiState::Splash) {
    splashStartMs_ = millis();
  }
  if (next == UiState::ProjectEdit || next == UiState::PlaybackMenu) {
    sequencer_->setProject(&storage_->at(selectedProject_));
    lastPlaybackStep_ = sequencer_->currentStep();
  }
  if (next != UiState::Rename) {
    openAfterRename_ = false;
  }
}

void UiController::markDirty() {
  needsRedraw_ = true;
}

void UiController::updateSplash() {
  if (millis() - splashStartMs_ > 1200 || buttons_->wasPressed(ButtonId::Ok) ||
      buttons_->wasPressed(ButtonId::Back)) {
    switchState(UiState::ProjectList);
  }
}

void UiController::updateProjectList() {
  uint8_t count = storage_->count();
  if (count == 0) {
    return;
  }

  if (buttons_->wasPressed(ButtonId::Up) && selectedProject_ > 0) {
    selectedProject_--;
    markDirty();
  }
  if (buttons_->wasPressed(ButtonId::Down) && selectedProject_ + 1 < count) {
    selectedProject_++;
    markDirty();
  }

  if (selectedProject_ < listOffset_) {
    listOffset_ = selectedProject_;
    markDirty();
  }
  if (selectedProject_ >= listOffset_ + kItemsPerPage) {
    uint8_t newOffset = selectedProject_ - kItemsPerPage + 1;
    listOffset_ = newOffset;
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Ok)) {
    cursorRow_ = 0;
    cursorColumn_ = 0;
    switchState(UiState::ProjectEdit);
    return;
  }

  if (buttons_->wasPressed(ButtonId::Func1)) {
    if (!storage_->full()) {
      selectedProject_ = storage_->createProject("New");
      pendingSave_ = true;
      strncpy(renameBuffer_, storage_->at(selectedProject_).name, sizeof(renameBuffer_) - 1);
      renameBuffer_[sizeof(renameBuffer_) - 1] = '\0';
      size_t nameLen = strlen(renameBuffer_);
      if (nameLen >= kProjectNameLength) {
        nameLen = kProjectNameLength - 1;
      }
      renameCursor_ = static_cast<uint8_t>(nameLen);
      openAfterRename_ = true;
      switchState(UiState::Rename);
      return;
    }
  }

  if (buttons_->wasPressed(ButtonId::Func2)) {
    strncpy(renameBuffer_, storage_->at(selectedProject_).name, sizeof(renameBuffer_) - 1);
    renameBuffer_[sizeof(renameBuffer_) - 1] = '\0';
    size_t nameLen = strlen(renameBuffer_);
    if (nameLen >= kProjectNameLength) {
      nameLen = kProjectNameLength - 1;
    }
    renameCursor_ = static_cast<uint8_t>(nameLen);
    openAfterRename_ = false;
    switchState(UiState::Rename);
    return;
  }

  if (buttons_->wasPressed(ButtonId::Func3)) {
    switchState(UiState::ConfirmDelete);
    return;
  }
}

void UiController::updateRename() {
  bool changed = false;
  auto insertChar = [&](int8_t direction) {
    size_t len = strnlen(renameBuffer_, kProjectNameLength);
    char current = renameBuffer_[renameCursor_];
    char next = cycleChar(current, direction);

    // Overwrite at cursor; only extend when editing the terminator.
    renameBuffer_[renameCursor_] = next;
    if (renameCursor_ >= len && renameCursor_ + 1 <= kProjectNameLength) {
      renameBuffer_[renameCursor_ + 1] = '\0';
    }
    if (renameCursor_ + 1 < kProjectNameLength) {
      renameCursor_++;
    }
    changed = true;
  };

  if (buttons_->wasPressed(ButtonId::Left) && renameCursor_ > 0) {
    renameCursor_--;
    markDirty();
  }
  if (buttons_->wasPressed(ButtonId::Right) && renameCursor_ + 1 < kProjectNameLength) {
    renameCursor_++;
    markDirty();
  }
  if (buttons_->wasPressed(ButtonId::Up)) {
    insertChar(+1);
  }
  if (buttons_->wasPressed(ButtonId::Down)) {
    insertChar(-1);
  }
  if (buttons_->wasPressed(ButtonId::Func1)) {
    renameBuffer_[renameCursor_] = ' ';
    if (renameCursor_ + 1 < kProjectNameLength) {
      renameCursor_++;
    }
    changed = true;
  }
  if (buttons_->wasPressed(ButtonId::Func2)) {
    size_t len = strnlen(renameBuffer_, kProjectNameLength);
    if (renameCursor_ >= len && renameCursor_ > 0) {
      renameCursor_--;
      len = strnlen(renameBuffer_, kProjectNameLength);
    }
    if (renameCursor_ < len) {
      for (size_t i = renameCursor_; i < len; ++i) {
        renameBuffer_[i] = renameBuffer_[i + 1];
      }
      changed = true;
    }
  }
  if (changed) {
    renameBuffer_[kProjectNameLength] = '\0';
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Ok) || buttons_->wasPressed(ButtonId::Func3)) {
    trimTrailingSpaces(renameBuffer_);
    ensureNameNotEmpty(renameBuffer_);
    storage_->renameProject(selectedProject_, renameBuffer_);
    pendingSave_ = true;
    if (openAfterRename_) {
      switchState(UiState::ProjectEdit);
    } else {
      switchState(UiState::ProjectList);
    }
    return;
  }

  if (buttons_->wasPressed(ButtonId::Back)) {
    if (openAfterRename_) {
      storage_->deleteProject(selectedProject_);
      if (selectedProject_ >= storage_->count()) {
        selectedProject_ = storage_->count() ? storage_->count() - 1 : 0;
      }
    }
    switchState(UiState::ProjectList);
  }
}

void UiController::updateConfirmDelete() {
  if (buttons_->wasPressed(ButtonId::Ok)) {
    storage_->deleteProject(selectedProject_);
    if (selectedProject_ >= storage_->count()) {
      selectedProject_ = storage_->count() ? storage_->count() - 1 : 0;
    }
    pendingSave_ = true;
    switchState(UiState::ProjectList);
    return;
  }
  if (buttons_->wasPressed(ButtonId::Back) || buttons_->wasPressed(ButtonId::Func3)) {
    switchState(UiState::ProjectList);
  }
}

void UiController::updateProjectEdit() {
  Project& project = storage_->at(selectedProject_);
  bool moved = false;

  if (buttons_->wasPressed(ButtonId::Up) && cursorRow_ > 0) {
    cursorRow_--;
    moved = true;
  }
  if (buttons_->wasPressed(ButtonId::Down) && cursorRow_ + 1 < kNoteRows) {
    cursorRow_++;
    moved = true;
  }
  if (buttons_->wasPressed(ButtonId::Left)) {
    if (cursorColumn_ == 0) {
      cursorColumn_ = kNoteColumns - 1;
    } else {
      cursorColumn_--;
    }
    moved = true;
  }
  if (buttons_->wasPressed(ButtonId::Right)) {
    cursorColumn_ = (cursorColumn_ + 1) % kNoteColumns;
    moved = true;
  }
  if (moved) {
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Ok)) {
    project.toggleNote(cursorRow_, cursorColumn_);
    pendingSave_ = true;
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Func1)) {
    if (project.tempoBpm > 40) {
      project.tempoBpm -= 5;
      pendingSave_ = true;
      markDirty();
    }
  }
  if (buttons_->wasPressed(ButtonId::Func2)) {
    if (project.tempoBpm < 200) {
      project.tempoBpm += 5;
      pendingSave_ = true;
      markDirty();
    }
  }
  if (buttons_->wasPressed(ButtonId::Func3)) {
    switchState(UiState::PlaybackMenu);
    return;
  }
  if (buttons_->wasPressed(ButtonId::Back)) {
    switchState(UiState::ProjectList);
  }
}

void UiController::updatePlaybackMenu() {
  if (buttons_->wasPressed(ButtonId::Func1) || buttons_->wasPressed(ButtonId::Ok)) {
    if (sequencer_->state() == PlayState::Playing) {
      sequencer_->pause();
    } else {
      sequencer_->start();
    }
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Func2) || buttons_->isHeld(ButtonId::Func2)) {
    sequencer_->stop();
    sequencer_->setStep(0);
    lastPlaybackStep_ = 0;
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Left)) {
    uint8_t step = sequencer_->currentStep();
    if (step == 0) {
      step = kNoteColumns - 1;
    } else {
      --step;
    }
    sequencer_->setStep(step);
    lastPlaybackStep_ = step;
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Right)) {
    uint8_t step = (sequencer_->currentStep() + 1) % kNoteColumns;
    sequencer_->setStep(step);
    lastPlaybackStep_ = step;
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Up)) {
    Instrument current = sequencer_->instrument();
    Instrument next = (current == Instrument::Piano) ? Instrument::Electronic : Instrument::Piano;
    sequencer_->setInstrument(next);
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Down)) {
    Instrument current = sequencer_->instrument();
    Instrument next = (current == Instrument::Electronic) ? Instrument::Piano : Instrument::Electronic;
    sequencer_->setInstrument(next);
    markDirty();
  }

  if (buttons_->wasPressed(ButtonId::Back) || buttons_->wasPressed(ButtonId::Func3)) {
    sequencer_->stop();
    switchState(UiState::ProjectEdit);
    return;
  }
}

void UiController::animatePowerOn() {
  display_->setPower(true);
  const uint8_t frames = 28;
  const int16_t totalWidth = kScreenWidth * kTopDisplayCount;
  for (uint8_t frame = 0; frame < frames; ++frame) {
    wdt_reset();
    display_->clearAll();
    for (uint8_t row = 0; row < kNoteRows; ++row) {
      int16_t baseY = 6 + row * (kCellHeight + 1);
      int16_t x = (frame * 10 + row * 18) % totalWidth;
      uint8_t pulse = 2 + ((frame + row) % 4);
      display_->fillTopRect(x, baseY - pulse, 6, pulse + 2);
      display_->drawTopRect(x - 1, baseY - pulse - 1, 8, pulse + 4);
    }

    display_->clearBottom();
    String notesLine;
    notesLine.reserve(kNoteRows * 4);
    for (uint8_t i = 0; i < kNoteRows; ++i) {
      notesLine += kNoteNames[(i + (frame / 3)) % kNoteRows];
      if (i + 1 < kNoteRows) {
        notesLine += ' ';
      }
    }
    int16_t textWidth = notesLine.length() * 6;
    int16_t scroll = static_cast<int16_t>((frame * 6) % (kScreenWidth + textWidth));
    int16_t xOffset = kScreenWidth - scroll;
    display_->printBottomText(notesLine, xOffset, 24);
    display_->flush();
    delay(28);
  }
  display_->clearAll();
  display_->flush();
}

void UiController::animatePowerOff() {
  display_->setPower(true);
  const int16_t totalWidth = kScreenWidth * kTopDisplayCount;
  const int16_t centerY = kScreenHeight / 2;

  for (int16_t shrink = 0; shrink <= kScreenHeight / 2; shrink += 3) {
    wdt_reset();
    int16_t height = kScreenHeight - shrink * 2;
    int16_t y = shrink;
    display_->clearAll();
    display_->fillTopRect(0, y, totalWidth, height);
    display_->fillBottomRect(0, y, kScreenWidth, height);
    display_->flush();
    delay(18);
  }

  int16_t topCenterX = totalWidth / 2;
  int16_t bottomCenterX = kScreenWidth / 2;
  const int16_t lineHeight = 4;
  for (int16_t half = totalWidth / 2; half > 2; half -= 14) {
    wdt_reset();
    int16_t width = half * 2;
    display_->clearAll();
    display_->fillTopRect(topCenterX - half, centerY - lineHeight / 2, width, lineHeight);

    int16_t bottomHalf = half;
    if (bottomHalf > kScreenWidth / 2) {
      bottomHalf = kScreenWidth / 2;
    }
    display_->fillBottomRect(bottomCenterX - bottomHalf,
                             centerY - lineHeight / 2,
                             bottomHalf * 2,
                             lineHeight);

    display_->flush();
    delay(20);
  }

  for (int8_t size = 6; size >= 1; size -= 2) {
    wdt_reset();
    display_->clearAll();
    int16_t xTop = topCenterX - size / 2;
    int16_t yTop = centerY - size / 2;
    display_->fillTopRect(xTop, yTop, size, size);

    int16_t xBottom = bottomCenterX - size / 2;
    int16_t yBottom = centerY - size / 2;
    display_->fillBottomRect(xBottom, yBottom, size, size);

    display_->flush();
    delay(38);
  }

  display_->clearAll();
  display_->flush();
  display_->setPower(false);
}

void UiController::render() {
  needsRedraw_ = false;
  switch (state_) {
    case UiState::PoweredOff:
      renderPoweredOff();
      break;
    case UiState::Splash:
      renderSplash();
      break;
    case UiState::ProjectList:
      renderProjectList();
      break;
    case UiState::Rename:
      renderRename();
      break;
    case UiState::ConfirmDelete:
      renderConfirmDelete();
      break;
    case UiState::ProjectEdit:
      renderProjectEdit();
      break;
    case UiState::PlaybackMenu:
      renderPlaybackMenu();
      break;
  }
  display_->flush();
}

void UiController::renderPoweredOff() {
  display_->clearAll();
}

void UiController::renderSplash() {
  display_->clearTop();
  display_->clearBottom();
  display_->printTopText("MK Sequencer", 36, 18);
  display_->printTopText("Loading...", 44, 36);
  display_->printBottomText("Press OK to continue", 4, 24);
}

void UiController::renderProjectList() {
  display_->clearTop();
  display_->clearBottom();

  char header[32];
  snprintf(header, sizeof(header), "Projects (%u)", storage_->count());
  display_->printTopText(header, 4, 0);

  uint8_t count = storage_->count();
  uint8_t pageEnd = listOffset_ + kItemsPerPage;
  if (pageEnd > count) {
    pageEnd = count;
  }
  for (uint8_t i = listOffset_; i < pageEnd; ++i) {
    int16_t y = 14 + (i - listOffset_) * 8;
    if (i == selectedProject_) {
      display_->drawTopRect(2, y - 3, kScreenWidth * kTopDisplayCount - 4, 10);
      display_->printTopText(">", 6, y);
      display_->printTopText(storage_->at(i).name, 18, y);
    } else {
      display_->printTopText(storage_->at(i).name, 18, y);
    }
  }

  display_->printBottomText("OK Open", 0, 0);
  display_->printBottomText("F1 New  F2 Rename", 0, 16);
  display_->printBottomText("F3 Delete", 0, 32);
}

void UiController::renderRename() {
  display_->clearTop();
  display_->clearBottom();

  display_->printTopText("Rename project", 4, 0);
  display_->printTopText("Use arrows to edit", 4, 8);

  char buffer[kProjectNameLength + 2];
  strncpy(buffer, renameBuffer_, sizeof(buffer) - 1);
  buffer[sizeof(buffer) - 1] = '\0';
  display_->printTopText(buffer, 6, 28);

  int16_t cursorX = 6 + renameCursor_ * 6;
  display_->drawTopVerticalLine(cursorX, 24, 16);

  display_->printBottomText("OK Save  Back Cancel", 0, 0);
  display_->printBottomText("F1 Space  F2 Delete", 0, 16);
}

void UiController::renderConfirmDelete() {
  display_->clearTop();
  display_->clearBottom();

  const Project& project = storage_->at(selectedProject_);
  display_->printTopText("Delete project?", 4, 8);
  display_->printTopText(project.name, 4, 18);

  display_->printBottomText("OK Delete", 0, 0);
  display_->printBottomText("Back Cancel", 0, 16);
}

void UiController::renderProjectEdit() {
  display_->clearBottom();
  renderGrid();
  display_->printBottomText("OK Toggle", 0, 0);
  display_->printBottomText("F1 Tempo-  F2 Tempo+", 0, 16);
  display_->printBottomText("F3 Playback  Back List", 0, 32);
}

void UiController::renderPlaybackMenu() {
  display_->clearBottom();
  renderGrid();
  PlayState state = sequencer_->state();
  const char* playLabel = state == PlayState::Playing ? "F1 Pause" : "F1 Play";
  display_->printBottomText(playLabel, 0, 0);
  display_->printBottomText("F2 Stop", 0, 16);
  display_->printBottomText("F3 Exit", 0, 32);
  display_->printBottomText("< > Seek", 0, 48);
  display_->printBottomText(sequencer_->instrumentName(), 80, 0);
  display_->printBottomText("^/v Instrument", 80, 16);
}

void UiController::renderGrid() {
  display_->clearTop();
  const Project& project = storage_->at(selectedProject_);

  char info[40];
  snprintf(info, sizeof(info), "Project: %s", project.name);
  display_->printTopText(info, 0, 0);
  snprintf(info, sizeof(info), "Tempo: %u BPM", project.tempoBpm);
  display_->printTopText(info, 140, 0);
  if (sequencer_->state() == PlayState::Playing) {
    display_->printTopText("PLAY", 0, 8);
  } else if (sequencer_->state() == PlayState::Paused) {
    display_->printTopText("PAUSE", 0, 8);
  }

  // Piano area with note labels on the left edge of the virtual canvas.
  display_->drawTopRect(0, kGridOriginY - 1, kPianoWidth, kGridHeight + 2);
  for (uint8_t row = 0; row < kNoteRows; ++row) {
    int16_t y = kGridOriginY + row * kCellHeight;
    display_->printTopText(kNoteNames[row], 2, y + 1);
  }

  // Grid lines
  for (uint8_t col = 0; col <= kNoteColumns; ++col) {
    int16_t x = kGridOriginX + col * kCellWidth;
    display_->drawTopVerticalLine(x, kGridOriginY, kGridHeight);
  }
  for (uint8_t row = 0; row <= kNoteRows; ++row) {
    int16_t y = kGridOriginY + row * kCellHeight;
    display_->drawTopHorizontalLine(kGridOriginX, y, kGridWidth);
  }

  // Playback indicator
  if (sequencer_->state() == PlayState::Playing) {
    uint8_t displayStep = (sequencer_->currentStep() + 1) % kNoteColumns;
    int16_t px = kGridOriginX + displayStep * kCellWidth;
    display_->fillTopRect(px, kGridOriginY - 4, kCellWidth, 3);
  }

  // Notes
  for (uint8_t col = 0; col < kNoteColumns; ++col) {
    for (uint8_t row = 0; row < kNoteRows; ++row) {
      if (project.noteActive(row, col)) {
        int16_t x = kGridOriginX + col * kCellWidth + 2;
        int16_t y = kGridOriginY + row * kCellHeight + 1;
        display_->fillTopRect(x, y, kCellWidth - 3, kCellHeight - 2);
      }
    }
  }

  // Cursor highlight
  int16_t cx = kGridOriginX + cursorColumn_ * kCellWidth + 1;
  int16_t cy = kGridOriginY + cursorRow_ * kCellHeight + 1;
  display_->drawTopRect(cx, cy, kCellWidth - 1, kCellHeight - 1);
}

void UiController::saveProjects() {
  storage_->save();
  pendingSave_ = false;
}
