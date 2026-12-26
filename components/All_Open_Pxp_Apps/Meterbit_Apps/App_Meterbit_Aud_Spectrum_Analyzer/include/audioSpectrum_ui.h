/**
 * @file audioSpectrum_ui.h
 * @brief The Audio Spectrum app's controls on the web page.
 *
 * The patterns are in the order of audioVisualizer() in mtb_audio.cpp.
 */
#ifndef AUDIO_SPECTRUM_UI_H
#define AUDIO_SPECTRUM_UI_H

static const char* manifest = R"json(
{
  "name": "Audio Spectrum",
  "about": "Dancing bars for the sound around the device. Press the knob for the next pattern.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "dropDownTextField",
      "title": "Pattern",
      "state": "pattern",
      "dataset": "patterns",
      "defaultValue": 0,
      "command": { "app_command": 0, "args": ["pattern"] }
    },
    {
      "type": "radioGroup",
      "title": "Bars",
      "state": "bands",
      "default": 32,
      "options": [
        { "label": "8", "value": 8 },
        { "label": "16", "value": 16 },
        { "label": "24", "value": 24 },
        { "label": "32", "value": 32 },
        { "label": "64", "value": 64 }
      ],
      "command": { "app_command": 1, "args": ["bands"] }
    },
    {
      "type": "switch",
      "title": "Change patterns by itself",
      "state": "random",
      "default": false,
      "command": { "app_command": 2, "args": ["random"] }
    },
    {
      "type": "slider",
      "title": "Time for each pattern",
      "state": "seconds",
      "min": 2,
      "max": 120,
      "step": 1,
      "default": 4,
      "suffix": "seconds",
      "command": { "app_command": 3, "args": ["seconds"] }
    }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "patterns": [
      { "name": "Boxed Bars", "value": 0 },
      { "name": "Boxed Bars 2", "value": 1 },
      { "name": "Boxed Bars 3", "value": 2 },
      { "name": "Red Bars", "value": 3 },
      { "name": "Color Bars", "value": 4 },
      { "name": "Twins", "value": 5 },
      { "name": "Twins 2", "value": 6 },
      { "name": "Double Peak", "value": 7 },
      { "name": "Triple Peak", "value": 8 },
      { "name": "Centre Bars", "value": 9 },
      { "name": "Centre Bars 2", "value": 10 },
      { "name": "Black Bars", "value": 11 },
      { "name": "Gradient", "value": 12 },
      { "name": "Checkerboard", "value": 13 },
      { "name": "Rainbow", "value": 14 },
      { "name": "Stripes", "value": 15 },
      { "name": "Diagonal", "value": 16 },
      { "name": "Vertical Gradient", "value": 17 },
      { "name": "Zigzag", "value": 18 },
      { "name": "Dots", "value": 19 },
      { "name": "Color Fade", "value": 20 },
      { "name": "Pulse", "value": 21 },
      { "name": "Flash", "value": 22 }
    ]
  }
}
)json";

#endif
