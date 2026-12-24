// Windows desktop simulator (milestone 2): laptop keys stand in for the
// buttons and the wheel, a window shows the LEDs, MIDI goes to a synth.
//
// This file: options, window, key map. The looper runs in Engine.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Engine.h"
#include "Renderer.h"
#include "Sounds.h"
#include "WinMidiOut.h"

namespace {

constexpr uint8_t kDimGlowLevel = 90;  // of 255, when F2 is on

struct Options {
  std::string port = "LoopBe";
  std::string playFile;
  bool scale = false;
  bool log = false;
};

// One line of a --play file: "<ms> down|up <SDL key name>".
struct ScriptedKey {
  uint64_t ms;
  bool down;
  SDL_Scancode key;
};

struct TimingStats {
  int count = 0;
  int64_t sumUs = 0;
  int32_t maxUs = 0;
  int over2ms = 0;
};

void listPorts() {
  std::printf("MIDI output ports:\n");
  for (const auto& n : WinMidiOut::portNames()) std::printf("  %s\n", n.c_str());
}

void playScale(WinMidiOut& midi) {
  const looper::SongSettings s;
  for (uint8_t ch = 1; ch <= looper::kNumTracks; ++ch) {
    std::printf("channel %d: %s\n", ch, looper::kSounds[ch - 1].name);
    midi.noteOn(s.metronome.channel, s.metronome.accentNote, s.metronome.accentVelocity);
    for (uint8_t note : s.padNotes) {
      midi.noteOn(ch, note, 100);
      SDL_Delay(120);
      midi.noteOff(ch, note);
    }
    midi.noteOff(s.metronome.channel, s.metronome.accentNote);
  }
}

bool loadScript(const std::string& path, std::vector<ScriptedKey>& out) {
  std::ifstream file(path);
  if (!file) return false;
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    uint64_t ms;
    std::string action, key;
    if (!(in >> ms >> action >> key)) return false;
    const SDL_Scancode code = SDL_GetScancodeFromName(key.c_str());
    if (code == SDL_SCANCODE_UNKNOWN || (action != "down" && action != "up")) return false;
    out.push_back({ms, action == "down", code});
  }
  return true;
}

void savePicture(SDL_Renderer* r) {
  static int n = 0;
  const std::string name = "sim-" + std::to_string(++n) + ".bmp";
  if (SDL_Surface* s = SDL_RenderReadPixels(r, nullptr)) {
    std::printf(SDL_SaveBMP(s, name.c_str()) ? "saved %s\n" : "could not save %s\n", name.c_str());
    SDL_DestroySurface(s);
  }
}

// Keys by physical position, so other keyboard layouts work the same.
int padForKey(SDL_Scancode k) {
  static const SDL_Scancode pads[looper::kNumPads] = {
      SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F,
      SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K};
  for (int i = 0; i < looper::kNumPads; ++i)
    if (pads[i] == k) return i;
  return -1;
}

void printLog(Engine& engine, TimingStats& stats) {
  for (const auto& e : engine.takeLog()) {
    char late[24] = "live";
    if (e.lateUs >= 0) {
      std::snprintf(late, sizeof late, "+%.2f ms", e.lateUs / 1000.0);
      ++stats.count;
      stats.sumUs += e.lateUs;
      stats.maxUs = std::max(stats.maxUs, e.lateUs);
      if (e.lateUs > 2000) ++stats.over2ms;
    }
    std::printf("tick %6lld  ch %2d  %-3s  note %3d  vel %3d  %s\n", (long long)e.tick, e.channel,
                e.on ? "on" : "off", e.note, e.velocity, late);
  }
}

int runWindow(WinMidiOut& midi, const Options& opt) {
  std::vector<ScriptedKey> script;
  if (!opt.playFile.empty() && !loadScript(opt.playFile, script)) {
    std::printf("Cannot read key script %s\n", opt.playFile.c_str());
    return 1;
  }
  SDL_SetMainReady();
  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;
  if (!SDL_Init(SDL_INIT_VIDEO) ||
      !SDL_CreateWindowAndRenderer("Looper simulator", kViewW, kViewH, SDL_WINDOW_RESIZABLE, &window,
                                   &renderer)) {
    std::printf("Cannot open the window: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderLogicalPresentation(renderer, kViewW, kViewH, SDL_LOGICAL_PRESENTATION_LETTERBOX);

  Engine engine(midi, opt.log);
  engine.start();
  TimingStats stats;
  const std::string port = midi.portName();
  const uint64_t t0 = SDL_GetTicks();
  uint64_t nextFrame = t0;
  size_t nextKey = 0;
  bool running = true, dimGlow = false, picture = false;

  while (running) {
    // Sleep until a key arrives, so presses are not delayed to the next frame.
    uint64_t now = SDL_GetTicks();
    uint64_t wake = nextFrame;
    if (nextKey < script.size()) wake = std::min(wake, t0 + script[nextKey].ms);
    SDL_Event e;
    bool have = SDL_WaitEventTimeout(&e, wake > now ? int(wake - now) : 0);
    while (have) {
      if (e.type == SDL_EVENT_QUIT) running = false;
      if ((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_KEY_UP) {
        const bool down = e.type == SDL_EVENT_KEY_DOWN;
        const SDL_Scancode k = e.key.scancode;
        const int pad = padForKey(k);
        if (pad >= 0) {
          engine.post({down ? Input::PadDown : Input::PadUp, pad});
        } else if (down) {
          if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_8)
            engine.post({Input::Toggle, k - SDL_SCANCODE_1});
          else if (k == SDL_SCANCODE_TAB && !(e.key.mod & SDL_KMOD_ALT))
            engine.post({Input::Sound});
          else if (k == SDL_SCANCODE_SPACE)  engine.post({Input::Record});
          else if (k == SDL_SCANCODE_RETURN) engine.post({Input::Wheel});
          else if (k == SDL_SCANCODE_F5)     engine.post({Input::NewSong});
          else if (k == SDL_SCANCODE_F12)    picture = true;
          else if (k == SDL_SCANCODE_ESCAPE) running = false;
          else if (k == SDL_SCANCODE_F2) {
            dimGlow = !dimGlow;
            engine.loopIdleLevel = dimGlow ? kDimGlowLevel : 0;
          }
        }
      }
      have = SDL_PollEvent(&e);
    }

    now = SDL_GetTicks();
    for (; nextKey < script.size() && now >= t0 + script[nextKey].ms; ++nextKey) {
      SDL_Event k{};
      k.type = script[nextKey].down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      k.key.scancode = script[nextKey].key;
      k.key.down = script[nextKey].down;
      SDL_PushEvent(&k);
    }
    if (now >= nextFrame) {
      drawFrame(renderer, engine.snapshot(), port, dimGlow);
      if (picture) savePicture(renderer);
      picture = false;
      SDL_RenderPresent(renderer);
      nextFrame = now + 16;
      if (opt.log) printLog(engine, stats);
    }
  }

  engine.stop();
  if (opt.log) {
    printLog(engine, stats);
    if (stats.count > 0)
      std::printf("timing: %d scheduled events, average %.2f ms late, worst %.2f ms, %d over 2 ms\n",
                  stats.count, stats.sumUs / 1000.0 / stats.count, stats.maxUs / 1000.0, stats.over2ms);
  }
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  Options opt;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--list-ports") {
      listPorts();
      return 0;
    } else if (a == "--port" && i + 1 < argc) {
      opt.port = argv[++i];
    } else if (a == "--play" && i + 1 < argc) {
      opt.playFile = argv[++i];
    } else if (a == "--scale") {
      opt.scale = true;
    } else if (a == "--log") {
      opt.log = true;
    } else {
      std::printf(
          "usage: program [options]\n"
          "  --list-ports     show MIDI output ports\n"
          "  --port <name>    use the first port containing <name> (default LoopBe)\n"
          "  --log            print every MIDI event and its timing\n"
          "  --scale          play a test scale on all sounds, then exit\n"
          "  --play <file>    replay timed keys; lines: <ms> down|up <key name>\n");
      return 1;
    }
  }

  WinMidiOut midi;
  if (midi.open(opt.port)) {
    std::printf("MIDI out: %s\n", midi.portName().c_str());
  } else {
    std::printf("No MIDI port matching \"%s\": running silently.\n", opt.port.c_str());
    listPorts();
  }
  for (uint8_t ch = 1; ch <= looper::kNumTracks; ++ch) midi.programChange(ch, looper::kSounds[ch - 1].program);
  if (opt.scale) {
    playScale(midi);
    return 0;
  }
  return runWindow(midi, opt);
}
