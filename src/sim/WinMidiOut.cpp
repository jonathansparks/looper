#include "WinMidiOut.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cctype>

namespace {
std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return s;
}
}  // namespace

std::vector<std::string> WinMidiOut::portNames() {
  std::vector<std::string> names;
  const UINT n = midiOutGetNumDevs();
  for (UINT i = 0; i < n; ++i) {
    MIDIOUTCAPSA caps{};
    const bool ok = midiOutGetDevCapsA(i, &caps, sizeof caps) == MMSYSERR_NOERROR;
    names.push_back(ok ? caps.szPname : "");  // keep index == device id
  }
  return names;
}

bool WinMidiOut::open(const std::string& nameContains) {
  close();
  const auto names = portNames();
  for (size_t i = 0; i < names.size(); ++i) {
    if (lower(names[i]).find(lower(nameContains)) == std::string::npos) continue;
    HMIDIOUT h = nullptr;
    if (midiOutOpen(&h, UINT(i), 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) continue;
    handle_ = h;
    portName_ = names[i];
    return true;
  }
  return false;
}

void WinMidiOut::close() {
  if (!handle_) return;
  allNotesOff();
  midiOutClose(static_cast<HMIDIOUT>(handle_));
  handle_ = nullptr;
  portName_.clear();
}

void WinMidiOut::send(uint8_t status, uint8_t channel, uint8_t d1, uint8_t d2) {
  if (!handle_ || channel < 1 || channel > 16) return;
  const DWORD msg = DWORD(status | (channel - 1)) | DWORD(d1 & 0x7F) << 8 | DWORD(d2 & 0x7F) << 16;
  midiOutShortMsg(static_cast<HMIDIOUT>(handle_), msg);
}

void WinMidiOut::noteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
  send(0x90, channel, note, velocity);
}
void WinMidiOut::noteOff(uint8_t channel, uint8_t note) { send(0x80, channel, note, 0); }
void WinMidiOut::programChange(uint8_t channel, uint8_t program) { send(0xC0, channel, program, 0); }

void WinMidiOut::allNotesOff() {
  for (uint8_t ch = 1; ch <= 16; ++ch) send(0xB0, ch, 123, 0);  // CC 123 = all notes off
}
