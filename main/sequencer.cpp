#include "sequencer.h"

#include <Arduino.h>
#include <avr/interrupt.h>
#include <math.h>

namespace {
constexpr uint16_t kNoteFrequencies[kNoteRows] = {
    262, 294, 330, 349, 392, 440, 494, 523};
constexpr uint16_t kSampleRate = 8000;
constexpr uint8_t kMidPwm = 128;
constexpr uint8_t kAttackSamples = 40;  // ~5 мс при 8 кГц

Sequencer* g_activeSequencer = nullptr;
int8_t kSineTable[256];
bool kSineReady = false;

inline uint32_t phaseIncrement(uint16_t freq) {
  return static_cast<uint32_t>((static_cast<uint64_t>(freq) << 32) / kSampleRate);
}

void initSineTable() {
  if (kSineReady) return;
  for (uint16_t i = 0; i < 256; ++i) {
    double angle = (2.0 * M_PI * static_cast<double>(i)) / 256.0;
    int16_t val = static_cast<int16_t>(round(sin(angle) * 120.0));
    if (val > 127) val = 127;
    if (val < -128) val = -128;
    kSineTable[i] = static_cast<int8_t>(val);
  }
  kSineReady = true;
}
}  // namespace

Sequencer::Sequencer()
    : buzzerPin_(kPinBuzzer),
      state_(PlayState::Stopped),
      project_(nullptr),
      stepIndex_(0),
      lastStepAt_(0),
      activeNoteCount_(0),
      instrument_(Instrument::Piano),
      voices_{},
      lastPwm_(kMidPwm) {}

void Sequencer::begin(uint8_t buzzerPin) {
  buzzerPin_ = buzzerPin;
  pinMode(buzzerPin_, OUTPUT);
  DDRB |= _BV(DDB5);  // PB5 = D11 = OC1A

  // Timer1: prepare 8-bit fast PWM on OC1A (pin 11), ~62.5 kHz, duty from OCR1A.
  // Leave COM1A1 cleared so the pin is disconnected until playback starts.
  TCCR1A = _BV(WGM10);
  TCCR1B = _BV(WGM12) | _BV(CS10);  // prescaler 1
  OCR1A = kMidPwm;

  // Timer2: CTC at ~8 kHz sample rate to feed PWM, interrupt enabled only when playing.
  TCCR2A = _BV(WGM21);
  TCCR2B = _BV(CS22);  // prescaler 64
  OCR2A = 31;          // 16MHz / (64*(31+1)) ~= 8.0 kHz
  TIMSK2 = 0;

  initSineTable();
  g_activeSequencer = this;
  stop();
}

void Sequencer::setProject(Project* project) {
  project_ = project;
  stepIndex_ = 0;
  activeNoteCount_ = 0;
  silenceOutput();
}

void Sequencer::start() {
  if (!project_) {
    return;
  }
  unsigned long now = millis();
  enableAudioOutput();
  lastStepAt_ = now;
  state_ = PlayState::Playing;
  triggerStep();
}

void Sequencer::pause() {
  if (state_ == PlayState::Playing) {
    state_ = PlayState::Paused;
    disableAudioOutput();
    silenceOutput();
  }
}

void Sequencer::stop() {
  state_ = PlayState::Stopped;
  activeNoteCount_ = 0;
  for (uint8_t i = 0; i < kMaxVoices; ++i) {
    voices_[i].active = false;
  }
  disableAudioOutput();
  silenceOutput();
}

void Sequencer::update(unsigned long now) {
  if (state_ != PlayState::Playing || !project_) {
    return;
  }

  unsigned long interval = stepIntervalMs();
  if (interval == 0) {
    interval = 50;
  }
  if (now - lastStepAt_ >= interval) {
    lastStepAt_ = now;
    stepIndex_ = (stepIndex_ + 1) % kNoteColumns;
    triggerStep();
  }
}

PlayState Sequencer::state() const {
  return state_;
}

void Sequencer::setInstrument(Instrument instrument) {
  noInterrupts();
  instrument_ = instrument;
  interrupts();
}

Instrument Sequencer::instrument() const {
  return instrument_;
}

const char* Sequencer::instrumentName() const {
  switch (instrument_) {
    case Instrument::Piano:
      return "Piano";
    case Instrument::Electronic:
      return "Electronic";
  }
  return "Unknown";
}

uint8_t Sequencer::currentStep() const {
  return stepIndex_;
}

void Sequencer::setStep(uint8_t step) {
  if (project_ == nullptr) {
    return;
  }
  stepIndex_ = step % kNoteColumns;
  if (state_ == PlayState::Playing) {
    lastStepAt_ = millis();
    triggerStep();
  } else {
    silenceOutput();
  }
}

unsigned long Sequencer::stepIntervalMs() const {
  uint16_t tempo = project_ ? project_->tempoBpm : kDefaultTempoBpm;
  if (tempo == 0) {
    tempo = kDefaultTempoBpm;
  }
  uint32_t denominator = static_cast<uint32_t>(tempo) * 4UL;
  if (denominator == 0) {
    return 0;
  }
  uint32_t interval = 60000UL / denominator;
  if (interval < 40) {
    interval = 40;
  }
  return interval;
}

void Sequencer::triggerStep() {
  if (!project_) {
    return;
  }
  uint8_t mask = project_->steps[stepIndex_];
  startVoices(mask);
}

void Sequencer::startVoices(uint8_t mask) {
  noInterrupts();
  activeNoteCount_ = 0;
  for (uint8_t i = 0; i < kMaxVoices; ++i) {
    voices_[i].active = false;
  }

  if (mask == 0) {
    interrupts();
    disableAudioOutput();
    silenceOutput();
    return;
  }

  for (int8_t row = kNoteRows - 1; row >= 0 && activeNoteCount_ < kMaxVoices; --row) {
    if (mask & (1 << row)) {
      Voice& v = voices_[activeNoteCount_++];
      v.active = true;
      v.phase = 0;
      v.phaseInc = phaseIncrement(kNoteFrequencies[row]);
      v.freq = kNoteFrequencies[row];
      v.attackSamples = kAttackSamples;
      switch (instrument_) {
        case Instrument::Piano:
          v.env = 52000;
          v.envDecay = 65450;  // медленное затухание для плавной ноты
          break;
        case Instrument::Electronic:
          v.env = 52000;
          v.envDecay = 65480;  // немного дольше, чтобы нота была слышна
          break;
      }
    }
  }
  if (activeNoteCount_ > 0) {
    enableAudioOutput();
  } else {
    disableAudioOutput();
    silenceOutput();
  }
  interrupts();
}

void Sequencer::silenceOutput() {
  OCR1A = kMidPwm;
  lastPwm_ = kMidPwm;
}

void Sequencer::enableAudioOutput() {
  // Reconnect PWM output and enable the sample ISR.
  pinMode(buzzerPin_, OUTPUT);
  OCR1A = kMidPwm;
  lastPwm_ = kMidPwm;
  TIMSK2 |= _BV(OCIE2A);
  TCCR1A = _BV(COM1A1) | _BV(WGM10);
}

void Sequencer::disableAudioOutput() {
  // Detach PWM output and stop feeding samples to silence the speaker fully.
  TIMSK2 &= ~_BV(OCIE2A);
  TCCR1A = _BV(WGM10);  // disconnect OC1A
  pinMode(buzzerPin_, OUTPUT);
  digitalWrite(buzzerPin_, LOW);
}

int16_t Sequencer::synthSample() {
  int32_t acc = 0;
  uint8_t activeNow = 0;
  for (uint8_t i = 0; i < kMaxVoices; ++i) {
    Voice& v = voices_[i];
    if (!v.active) continue;
    ++activeNow;

    uint8_t idx = static_cast<uint8_t>(v.phase >> 24);
    int16_t sample = 0;
    switch (instrument_) {
      case Instrument::Piano: {
        int16_t fundamental = kSineTable[idx];
        int16_t second = kSineTable[(idx * 2) & 0xFF] / 2;
        sample = fundamental + second;
        break;
      }
      case Instrument::Electronic: {
        // Мягкий аналоговый лид: синус + вторая гармоника + немного квадрата.
        sample = kSineTable[idx];
        sample += kSineTable[(idx * 2) & 0xFF] / 3;
        sample += (idx < 128) ? 35 : -35;
        sample = (sample * 3) / 4;  // чуть ослабить амплитуду
        break;
      }
    }

    int32_t scaled = (sample * static_cast<int32_t>(v.env)) >> 15;
    if (v.attackSamples > 0) {
      // Плавный fade-in: линейно наращиваем амплитуду за первые ~5 мс.
      uint16_t factor = static_cast<uint16_t>(kAttackSamples - v.attackSamples + 1);
      scaled = (scaled * factor) / kAttackSamples;
      v.attackSamples--;
    }
    acc += scaled;

    v.phase += v.phaseInc;
    v.env = static_cast<uint16_t>((static_cast<uint32_t>(v.env) * v.envDecay) >> 16);
    if (v.env < 500) {
      v.active = false;
    }
  }

  if (activeNow == 0) {
    activeNoteCount_ = 0;
    return 0;
  }

  uint8_t divisor = (activeNow < 2) ? 2 : activeNow;
  acc = acc / divisor;  // грубое ограничение амплитуды при нескольких голосах
  if (acc > 110) acc = 110;
  if (acc < -110) acc = -110;
  return static_cast<int16_t>(acc);
}

void Sequencer::onSampleTick() {
  if (state_ != PlayState::Playing || activeNoteCount_ == 0) {
    disableAudioOutput();
    silenceOutput();
    return;
  }
  int16_t s = synthSample();
  if (activeNoteCount_ == 0) {
    disableAudioOutput();
    silenceOutput();
    return;
  }
  uint8_t pwm = static_cast<uint8_t>(s + kMidPwm);
  // Лёгкое сглаживание, чтобы уменьшить шум и дребезг.
  lastPwm_ = static_cast<int16_t>((lastPwm_ * 3 + pwm) / 4);
  OCR1A = static_cast<uint8_t>(lastPwm_);
}

ISR(TIMER2_COMPA_vect) {
  if (g_activeSequencer) {
    g_activeSequencer->onSampleTick();
  }
}
