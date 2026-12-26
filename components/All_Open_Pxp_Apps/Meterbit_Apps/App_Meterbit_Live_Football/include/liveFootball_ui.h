/**
 * @file liveFootball_ui.h
 * @brief The Football app's controls on the web page.
 *
 * A league's value is its id at API-Football. If you add one that runs from January to December,
 * add it to playsWithinOneYear() in liveFootball.cpp too.
 */
#ifndef LIVE_FOOTBALL_UI_H
#define LIVE_FOOTBALL_UI_H

static const char* manifest = R"json(
{
  "name": "Football",
  "about": "Live scores, coming matches and league tables from API-Football. Needs a key.",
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
      "type": "dropDownTextField",
      "title": "League",
      "state": "league",
      "dataset": "leagues",
      "defaultValue": 39,
      "command": { "app_command": 0, "args": ["league"] }
    },
    {
      "type": "radioGroup",
      "title": "Show",
      "state": "view",
      "default": 0,
      "options": [
        { "label": "Matches, live ones first", "value": 0 },
        { "label": "League table", "value": 1 }
      ],
      "command": { "app_command": 1, "args": ["view"] }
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
            { "text": "api-football.com", "link": "https://www.api-football.com/pricing" }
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
    { "when": {"app_command": 2}, "text": "Key saved" }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "leagues": [
      { "name": "Premier League (England)", "value": 39 },
      { "name": "Championship (England)", "value": 40 },
      { "name": "FA Cup (England)", "value": 45 },
      { "name": "La Liga (Spain)", "value": 140 },
      { "name": "Serie A (Italy)", "value": 135 },
      { "name": "Bundesliga (Germany)", "value": 78 },
      { "name": "Ligue 1 (France)", "value": 61 },
      { "name": "Eredivisie (Netherlands)", "value": 88 },
      { "name": "Primeira Liga (Portugal)", "value": 94 },
      { "name": "Super Lig (Turkey)", "value": 203 },
      { "name": "Premiership (Scotland)", "value": 179 },
      { "name": "Champions League", "value": 2 },
      { "name": "Europa League", "value": 3 },
      { "name": "Conference League", "value": 848 },
      { "name": "World Cup", "value": 1 },
      { "name": "Euro Championship", "value": 4 },
      { "name": "Africa Cup of Nations", "value": 6 },
      { "name": "CAF Champions League", "value": 12 },
      { "name": "NPFL (Nigeria)", "value": 399 },
      { "name": "Premier Soccer League (South Africa)", "value": 288 },
      { "name": "Premier League (Egypt)", "value": 233 },
      { "name": "MLS (United States)", "value": 253 },
      { "name": "Liga MX (Mexico)", "value": 262 },
      { "name": "Serie A (Brazil)", "value": 71 },
      { "name": "Liga Profesional (Argentina)", "value": 128 },
      { "name": "Pro League (Saudi Arabia)", "value": 307 },
      { "name": "J1 League (Japan)", "value": 98 }
    ]
  }
}
)json";

#endif
