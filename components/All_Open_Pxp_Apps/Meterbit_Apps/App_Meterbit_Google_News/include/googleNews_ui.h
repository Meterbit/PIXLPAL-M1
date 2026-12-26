/**
 * @file googleNews_ui.h
 * @brief The World Headlines app's controls on the web page.
 *
 * Only languages that the panel's letters can write are offered.
 */
#ifndef GOOGLE_NEWS_UI_H
#define GOOGLE_NEWS_UI_H

static const char* manifest = R"json(
{
  "name": "World Headlines",
  "about": "Top headlines from GNews. Needs a free key. Press the knob to get them again.",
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
    { "type": "borderButton", "label": "Get the headlines again", "command": {"app_command": 0} },
    {
      "type": "slider",
      "title": "Get new ones every",
      "state": "minutes",
      "min": 15,
      "max": 240,
      "step": 15,
      "default": 30,
      "suffix": "minutes",
      "command": { "app_command": 1, "args": ["minutes"] }
    },
    {
      "type": "dropDownTextField",
      "title": "Language",
      "state": "language",
      "dataset": "languages",
      "defaultValue": "en",
      "command": { "app_command": 3, "args": ["language"] }
    },
    {
      "type": "textField",
      "title": "API key",
      "state": "hasKey",
      "obscureText": true,
      "maxLength": 200,
      "emptyHint": "Paste the key here",
      "filledHint": "Saved. Paste a new key to replace it.",
      "command": { "app_command": 2, "args": ["key"] }
    },
    {
      "type": "richTextBlock",
      "title": "Where to get the key",
      "blocks": [
        {
          "type": "bullet",
          "spans": [
            { "text": "Open an account at " },
            { "text": "gnews.io", "link": "https://gnews.io/register" }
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
    { "when": {"app_command": 0}, "text": "Getting them" },
    { "when": {"app_command": 2}, "text": "Key saved" }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "languages": [
      { "name": "English", "value": "en" },
      { "name": "Spanish", "value": "es" },
      { "name": "French", "value": "fr" },
      { "name": "German", "value": "de" },
      { "name": "Italian", "value": "it" },
      { "name": "Portuguese", "value": "pt" },
      { "name": "Dutch", "value": "nl" },
      { "name": "Norwegian", "value": "no" },
      { "name": "Swedish", "value": "sv" },
      { "name": "Romanian", "value": "ro" }
    ]
  }
}
)json";

#endif
