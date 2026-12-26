/**
 * @file digitalArt_ui.h
 * @brief The Digital Art app's controls on the web page.
 */
#ifndef DIGITAL_ART_UI_H
#define DIGITAL_ART_UI_H

static const char* manifest = R"json(
{
  "name": "Digital Art",
  "about": "A gallery of pixel art, or pictures that PixelLab draws from your words. Press the knob for the next one.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "writeup",
      "title": "Status",
      "state": "status",
      "body": "..."
    },
    {
      "type": "radioGroup",
      "title": "Show",
      "state": "gallery",
      "default": true,
      "options": [
        { "label": "The gallery", "value": true },
        { "label": "Pictures from my own words", "value": false }
      ],
      "command": { "app_command": 0, "args": ["gallery"] }
    },
    { "type": "borderButton", "label": "Next picture", "command": {"app_command": 1} },
    {
      "type": "switch",
      "title": "Change gallery pictures by itself",
      "state": "cycle",
      "default": true,
      "command": { "app_command": 2, "args": ["cycle"] }
    },
    {
      "type": "slider",
      "title": "Time for each picture",
      "state": "seconds",
      "min": 10,
      "max": 600,
      "step": 10,
      "default": 100,
      "suffix": "seconds",
      "command": { "app_command": 3, "args": ["seconds"] }
    },
    {
      "type": "textField",
      "title": "Draw this (needs a PixelLab key)",
      "state": "prompt",
      "maxLength": 199,
      "emptyHint": "A red boat on a calm lake",
      "buttonLabel": "Draw",
      "command": { "app_command": 4, "args": ["prompt"] }
    },
    {
      "type": "textField",
      "title": "PixelLab key",
      "state": "hasKey",
      "obscureText": true,
      "maxLength": 200,
      "emptyHint": "Paste the key here",
      "filledHint": "Saved. Paste a new key to replace it.",
      "command": { "app_command": 5, "args": ["key"] }
    },
    {
      "type": "richTextBlock",
      "title": "Where to get the key",
      "blocks": [
        {
          "type": "bullet",
          "spans": [
            { "text": "Open an account at " },
            { "text": "pixellab.ai", "link": "https://www.pixellab.ai" }
          ]
        },
        { "type": "bullet", "text": "Copy the key from your account's page." },
        {
          "type": "bullet",
          "text": "Paste it above and press Save. It stays on this device and is never shown again."
        }
      ]
    }
  ],
  "toasts": [
    { "when": {"app_command": 1}, "text": "Getting another" },
    { "when": {"app_command": 4}, "text": "Asking for the picture" },
    { "when": {"app_command": 5}, "text": "Key saved" }
  ]
}
)json";

#endif
