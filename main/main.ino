#include <Wire.h>
#include <avr/wdt.h>

#include "buttons.h"
#include "config.h"
#include "display_manager.h"
#include "project.h"
#include "sequencer.h"
#include "tca_multiplexer.h"
#include "ui_controller.h"

TcaMultiplexer g_multiplexer(kTcaAddress);
DisplayManager g_display;
ButtonManager g_buttons;
ProjectStorage g_projects;
Sequencer g_sequencer;
UiController g_ui;

void setup() {
  // Turn off any previously enabled watchdog (e.g., after a reset).
  wdt_disable();

  Serial.begin(115200);
  Wire.begin();
  Wire.setClock(kI2cFastClock);

  g_multiplexer.begin();

  g_buttons.begin();

  bool displaysReady = g_display.begin(&g_multiplexer);
  if (!displaysReady) {
    Serial.println("Display init failed");
  }
  g_display.clearAll();
  g_display.flush();

  g_sequencer.begin(kPinBuzzer);

  g_projects.begin();

  g_ui.begin(&g_display, &g_buttons, &g_projects, &g_sequencer);

  // Enable watchdog to recover from unexpected hangs (2s timeout).
  wdt_enable(WDTO_2S);
  wdt_reset();
}

void loop() {
  g_ui.tick();
  wdt_reset();
  delay(16);
}
