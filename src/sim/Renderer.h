#pragma once
// Draws one frame: the LEDs exactly as computeLeds() returns them, and a
// text panel with the states the LEDs never show.

#include <SDL3/SDL.h>

#include <string>

#include "Engine.h"

constexpr int kViewW = 1180;
constexpr int kViewH = 700;

void drawFrame(SDL_Renderer* r, const Snapshot& s, const std::string& midiPort, bool dimGlow);
