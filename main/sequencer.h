#ifndef SEQUENCER_H
#define SEQUENCER_H

#include "config.h"
#include "project.h"

enum class PlayState {
  Stopped,
  Playing,
  Paused,
};

enum class Instrument {
  Piano,
  Electronic,
};

class Sequencer {
 public:
  Sequencer();

  void begin(uint8_t buzzerPin);
  void setProject(Project* project);

  void start();
  void pause();
  void stop();

  void update(unsigned long now);

  PlayState state() const;
  uint8_t currentStep() const;
  void setStep(uint8_t step);
  void setInstrument(Instrument instrument);
  Instrument instrument() const;
  const char* instrumentName() const;
  void onSampleTick();

 private:
  void enableAudioOutput();
  void disableAudioOutput();
  unsigned long stepIntervalMs() const;
  void triggerStep();
  void startVoices(uint8_t mask);
  void silenceOutput();

  struct Voice {
    bool active;
    uint32_t phase;
    uint32_t phaseInc;
    uint16_t env;
    uint16_t envDecay;
    uint16_t freq;
    uint8_t attackSamples;
  };

  static constexpr uint8_t kMaxVoices = kNoteRows;

  int16_t synthSample();

  uint8_t buzzerPin_;
  PlayState state_;
  Project* project_;
  uint8_t stepIndex_;
  unsigned long lastStepAt_;
  uint8_t activeNoteCount_;
  Instrument instrument_;
  Voice voices_[kMaxVoices];
  int16_t lastPwm_;
};

#endif  // SEQUENCER_H
