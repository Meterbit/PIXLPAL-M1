/**
 * @file stopwatch_ui.h
 * @brief The Stopwatch's name and its controls on the web page.
 */
#ifndef STOPWATCH_UI_H
#define STOPWATCH_UI_H

static const char* manifest = R"json(
{
  "name": "Stopwatch",
  "about": "Measures time with laps. It keeps running while another app is on the panel, but not without power.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    { "type": "writeup", "title": "Time", "state": "time", "body": "0:00.0" },
    { "type": "borderButton", "label": "Start or pause", "command": { "app_command": 0 } },
    { "type": "borderButton", "label": "Lap", "command": { "app_command": 1 } },
    { "type": "borderButton", "label": "Back to 0", "command": { "app_command": 2 } },
    { "type": "writeup", "title": "Laps", "state": "laps", "body": "No laps yet." },
    {
      "type": "colorList",
      "title": "Color",
      "state": "colors",
      "items": [ { "id": "digits", "label": "Digits", "default": "0xFF00FFFF" } ],
      "onChange": {
        "command": { "app_command": 3, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
    },
    {
      "type": "switch",
      "title": "Click sound",
      "state": "sound",
      "default": true,
      "command": { "app_command": 4, "args": ["sound"] }
    },
    {
      "type": "richTextBlock",
      "title": "On the device",
      "blocks": [
        { "type": "bullet", "text": "Press the knob to start or pause." },
        { "type": "bullet", "text": "Turn it for a lap." },
        { "type": "bullet", "text": "Hold it down to go back to 0." },
        { "type": "note", "text": "The knob is more exact than this page, as the network adds a short delay." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 2 }, "text": "Back to 0" }
  ]
}
)json";

#endif
