/**
 * @file newsAPI_ui.h
 * @brief The US News app's controls on the web page.
 */
#ifndef NEWS_API_UI_H
#define NEWS_API_UI_H

static const char* manifest = R"json(
{
  "name": "US News",
  "about": "Top headlines in the United States from NewsAPI. Needs a free key. Press the knob to get them again.",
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
      "title": "Subject",
      "state": "category",
      "dataset": "categories",
      "defaultValue": "general",
      "command": { "app_command": 3, "args": ["category"] }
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
            { "text": "newsapi.org", "link": "https://newsapi.org/register" }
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
    "categories": [
      { "name": "General", "value": "general" },
      { "name": "Business", "value": "business" },
      { "name": "Entertainment", "value": "entertainment" },
      { "name": "Health", "value": "health" },
      { "name": "Science", "value": "science" },
      { "name": "Sports", "value": "sports" },
      { "name": "Technology", "value": "technology" }
    ]
  }
}
)json";

#endif
