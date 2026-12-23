#pragma once
// MidiSink that sends to a Windows MIDI output port (winmm).
// If no port is open, every call is a silent no-op.

#include <string>
#include <vector>

#include "MidiSink.h"

class WinMidiOut : public looper::MidiSink {
 public:
  WinMidiOut() = default;
  ~WinMidiOut() override { close(); }
  WinMidiOut(const WinMidiOut&) = delete;
  WinMidiOut& operator=(const WinMidiOut&) = delete;

  static std::vector<std::string> portNames();

  // Opens the first port whose name contains `nameContains` (any case).
  bool open(const std::string& nameContains);
  void close();  // silences all channels first
  bool isOpen() const { return handle_ != nullptr; }
  const std::string& portName() const { return portName_; }

  void noteOn(uint8_t channel, uint8_t note, uint8_t velocity) override;
  void noteOff(uint8_t channel, uint8_t note) override;
  void programChange(uint8_t channel, uint8_t program);  // program 0-127
  void allNotesOff();

 private:
  void send(uint8_t status, uint8_t channel, uint8_t d1, uint8_t d2);

  void*       handle_ = nullptr;  // HMIDIOUT, kept out of this header
  std::string portName_;
};
