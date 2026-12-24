# Starts FluidSynth listening on the LoopBe1 virtual MIDI port, so the
# simulator can play it. Leave the window open; type "quit" to stop.
#
#   powershell -ExecutionPolicy Bypass -File scripts\start-synth.ps1
#
# Sound goes to the Windows default output. Use a USB audio adapter or similar:
# the laptop's Realtek speakers add about 150 ms (see README).
# Another output?  -AudioDevice "LG ULTRAGEAR (NVIDIA High Definition Audio)"
#                  (names: fluidsynth -o help, look for audio.wasapi.device)
# Crackling audio? Raise the buffer: -PeriodSize 128 -Periods 3
param(
  [string]$Port = 'LoopBe',
  [int]$PeriodSize = 64,
  [int]$Periods = 2,
  [int]$SampleRate = 48000,  # match the Windows output device
  [double]$Gain = 0.6,
  [string]$AudioDevice = 'default'
)

$fluid = Get-Command fluidsynth -ErrorAction SilentlyContinue
if (-not $fluid) { Write-Host 'fluidsynth not found: C:\msys64\ucrt64\bin must be on PATH.'; exit 1 }

$folder = Join-Path (Split-Path $PSScriptRoot -Parent) 'soundfonts'
$font = Get-ChildItem $folder -Filter *.sf2 -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $font) { Write-Host "No .sf2 file in $folder (see README)."; exit 1 }

# FluidSynth lists input ports as '0:LoopBe Internal MIDI'; pick ours by name.
$line = & $fluid.Source -o help | Where-Object { $_ -match '^midi\.winmidi\.device' }
$device = [regex]::Matches("$line", "'([^']*)'") | ForEach-Object { $_.Groups[1].Value } |
  Where-Object { $_ -like "*$Port*" } | Select-Object -First 1
if (-not $device) { Write-Host "No MIDI input port matching '$Port'."; exit 1 }

Write-Host "MIDI in: $device   SoundFont: $($font.Name)"
# MIDI input is never echoed back to the port: LoopBe1 mutes itself on feedback.
& $fluid.Source -a wasapi -m winmidi -g $Gain -r $SampleRate `
  -o "midi.winmidi.device=$device" `
  -o "audio.period-size=$PeriodSize" -o "audio.periods=$Periods" `
  -o "audio.wasapi.device=$AudioDevice" `
  $font.FullName
