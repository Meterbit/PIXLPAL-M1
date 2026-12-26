/**
 * @file polygonFX_ui.h
 * @brief The Currency Rates app's controls on the web page.
 */
#ifndef POLYGON_FX_UI_H
#define POLYGON_FX_UI_H

static const char* manifest = R"json(
{
  "name": "Currency Rates",
  "about": "The latest exchange rate between two currencies, from Polygon.io. Needs a key.",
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
      "title": "Currencies",
      "state": "pair",
      "dataset": "pairs",
      "defaultValue": "EUR/USD",
      "command": { "app_command": 0, "args": ["pair"] }
    },
    {
      "type": "textField",
      "title": "Or type two others",
      "maxLength": 7,
      "emptyHint": "For example EUR/CHF",
      "buttonLabel": "Show",
      "command": { "app_command": 0, "args": ["pair"] }
    },
    {
      "type": "slider",
      "title": "Ask for the rate every",
      "state": "seconds",
      "min": 30,
      "max": 900,
      "step": 30,
      "default": 60,
      "suffix": "seconds",
      "command": { "app_command": 1, "args": ["seconds"] }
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
            { "text": "polygon.io", "link": "https://polygon.io" }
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
    "pairs": [
      "EUR/USD",
      "GBP/USD",
      "USD/JPY",
      "USD/CHF",
      "AUD/USD",
      "USD/CAD",
      "NZD/USD",
      "EUR/GBP",
      "EUR/JPY",
      "GBP/JPY",
      "USD/CNY",
      "USD/INR",
      "USD/NGN",
      "EUR/NGN",
      "GBP/NGN",
      "USD/GHS",
      "USD/KES",
      "USD/ZAR",
      "USD/EGP",
      "USD/BRL",
      "USD/MXN",
      "USD/TRY",
      "USD/AED",
      "USD/SAR",
      "USD/KRW",
      "USD/SGD",
      "USD/SEK",
      "USD/PLN"
    ]
  }
}
)json";

#endif
