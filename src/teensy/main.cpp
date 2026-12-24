// Teensy 4.1 firmware: buttons in, USB MIDI out, around the looper core.
//
// Serial commands (any speed):
//   ?  status and timing     n  new song (erases all loops)
//   s  resend all sounds     t  play the self-test (starts a new song)
#include <Arduino.h>
#include <usb_dev.h>

#include "Controls.h"
#include "Looper.h"
#include "Pins.h"
#include "SelfTest.h"
#include "Status.h"
#include "UsbMidiOut.h"

#ifdef LOOPER_DIRECT_BUTTONS
#include "DirectButtons.h"
using ButtonReader = DirectButtons;
#else
#include "ShiftButtons.h"
using ButtonReader = ShiftButtons;
#endif

namespace {

constexpr uint32_t kScanUs = 250;

UsbMidiOut midiOut;
looper::Looper core(midiOut);
looper::Controls controls(core);
ButtonReader buttons;
Status status;

uint32_t lastScanUs = 0, lastLoopUs = 0;
uint32_t lastMask = 0, firstClosedUs = 0;
int  shownSound = 0;
bool usbReady = false;
uint32_t usbReadyMs = 0;
bool soundsSent = false;

bool testing = false;
uint32_t testStartMs = 0;
int testStep = 0;

uint32_t readSwitches() {
  uint32_t mask = buttons.read();
  if (!digitalReadFast(pins::kRecord)) mask |= 1u << looper::kRecordBit;
  if (!digitalReadFast(pins::kWheel)) mask |= 1u << looper::kWheelBit;
  return mask;
}

// While the self-test runs, its script replaces the real switches.
uint32_t selfTestMask(uint32_t nowUs) {
  const uint32_t ms = millis() - testStartMs;
  while (testStep + 1 < kSelfTestSteps && ms >= kSelfTest[testStep + 1].ms) ++testStep;
  if (testStep == kSelfTestSteps - 1) {
    testing = false;
    core.newSong(nowUs, core.settings());
    status.line("self-test done");
    status.printTiming();
    return 0;
  }
  return ms >= kSelfTest[testStep].ms ? kSelfTest[testStep].mask : 0;
}

void readCommands(uint32_t nowUs) {
  if (!Serial.available()) return;
  switch (Serial.read()) {
    case '?':
      status.print(core);
      status.printTiming();
      break;
    case 'n':
      testing = false;
      core.newSong(nowUs, core.settings());
      break;
    case 's':
      midiOut.selectAllSounds();
      break;
    case 't':
      core.newSong(nowUs, core.settings());
      status.maxLoopUs = status.maxPressUs = 0;
      status.line("self-test: 12 seconds");
      testing = true;
      testStep = 0;
      testStartMs = millis();
      break;
    default:
      break;
  }
}

// Sends the sound selections shortly after the computer connects.
void watchUsb() {
  const bool ready = usb_configuration != 0;
  if (ready != usbReady) {
    usbReady = ready;
    usbReadyMs = millis();
    soundsSent = false;
  }
  if (ready && !soundsSent && millis() - usbReadyMs > 500) {
    midiOut.selectAllSounds();
    soundsSent = true;
  }
}

}  // namespace

void setup() {
  pinMode(pins::kRecord, INPUT_PULLUP);
  pinMode(pins::kWheel, INPUT_PULLUP);
  buttons.begin();
  delay(10);  // let the pull-ups settle before the first scan
  lastLoopUs = micros();
}

void loop() {
  const uint32_t now = micros();
  status.maxLoopUs = max(status.maxLoopUs, now - lastLoopUs);
  lastLoopUs = now;

  bool pressed = false;
  if (now - lastScanUs >= kScanUs) {
    lastScanUs = now;
    const uint32_t mask = testing ? selfTestMask(now) : readSwitches();
    if (mask & ~lastMask) firstClosedUs = now;
    lastMask = mask;
    pressed = controls.update(mask, now) && mask;
  }
  core.update(now);

  // Again on every selection, in case the synth was started late.
  if (core.selectedSound() != shownSound) {
    shownSound = core.selectedSound();
    midiOut.selectSound(shownSound);
  }
  watchUsb();
  if (midiOut.flush() && pressed) {
    status.lastPressUs = micros() - firstClosedUs;
    status.maxPressUs = max(status.maxPressUs, status.lastPressUs);
  }

  while (usbMIDI.read()) {}  // discard anything the computer sends
  readCommands(now);
  status.update(core, millis());
}
