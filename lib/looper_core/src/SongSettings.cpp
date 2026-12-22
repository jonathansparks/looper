#include "SongSettings.h"

namespace looper {

SettingsError validate(const SongSettings& s) {
  if (s.tempoCentiBpm < 2000 || s.tempoCentiBpm > 40000) return SettingsError::BadTempo;

  if (s.beatsPerBar < 1 || s.beatsPerBar > 16) return SettingsError::BadTimeSignature;
  if (s.beatUnit != 2 && s.beatUnit != 4 && s.beatUnit != 8 && s.beatUnit != 16)
    return SettingsError::BadTimeSignature;

  for (uint8_t n : s.padNotes)
    if (n > 127) return SettingsError::BadPadNote;

  const auto& m = s.metronome;
  if (m.channel < 9 || m.channel > 16) return SettingsError::BadMetronome;
  if (m.accentNote > 127 || m.beatNote > 127) return SettingsError::BadMetronome;
  if (m.accentVelocity < 1 || m.accentVelocity > 127) return SettingsError::BadMetronome;
  if (m.beatVelocity < 1 || m.beatVelocity > 127) return SettingsError::BadMetronome;
  if (m.clickLengthTicks < 1 || m.clickLengthTicks >= ticksPerBeat(s)) return SettingsError::BadMetronome;

  const auto& l = s.length;
  if (l.firstLoopMaxBars < 1) return SettingsError::BadLengthPolicy;
  if (l.preRollTicks >= ticksPerBar(s)) return SettingsError::BadLengthPolicy;
  if (l.numAllowed < 1 || l.numAllowed > kMaxLengthMultiples) return SettingsError::BadLengthPolicy;
  for (int i = 0; i < l.numAllowed; ++i)
    if (l.allowedHalfMultiples[i] < 1) return SettingsError::BadLengthPolicy;

  return SettingsError::Ok;
}

}  // namespace looper
