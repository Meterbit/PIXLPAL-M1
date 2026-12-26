/**
 * @file rssNews_ui.h
 * @brief The News Feeds app's controls on the web page.
 */
#ifndef RSS_NEWS_UI_H
#define RSS_NEWS_UI_H

static const char* manifest = R"json(
{
  "name": "News Feeds",
  "about": "Headlines from news sites and from any RSS feed you like. No key needed.",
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
      "type": "switch",
      "title": "BBC News",
      "state": "bbc",
      "default": true,
      "command": { "app_command": 0, "args": ["bbc"] }
    },
    {
      "type": "switch",
      "title": "NPR",
      "state": "npr",
      "default": false,
      "command": { "app_command": 0, "args": ["npr"] }
    },
    {
      "type": "switch",
      "title": "Al Jazeera",
      "state": "aljazeera",
      "default": false,
      "command": { "app_command": 0, "args": ["aljazeera"] }
    },
    {
      "type": "switch",
      "title": "Sky News",
      "state": "sky",
      "default": false,
      "command": { "app_command": 0, "args": ["sky"] }
    },
    {
      "type": "textField",
      "title": "Another RSS feed",
      "state": "ownFeed",
      "maxLength": 199,
      "emptyHint": "https://...",
      "command": { "app_command": 1, "args": ["url"] }
    },
    {
      "type": "slider",
      "title": "Get new ones every",
      "state": "minutes",
      "min": 5,
      "max": 120,
      "step": 5,
      "default": 15,
      "suffix": "minutes",
      "command": { "app_command": 2, "args": ["minutes"] }
    }
  ],
  "toasts": [
    { "when": {"app_command": 1}, "text": "Feed saved" }
  ]
}
)json";

#endif
