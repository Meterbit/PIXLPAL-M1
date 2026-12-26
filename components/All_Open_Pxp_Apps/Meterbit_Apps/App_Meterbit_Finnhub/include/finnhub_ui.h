/**
 * @file finnhub_ui.h
 * @brief The Stocks app's controls on the web page.
 */
#ifndef FINNHUB_UI_H
#define FINNHUB_UI_H

static const char* manifest = R"json(
{
  "name": "Stocks",
  "about": "Prices of the shares you choose, from Finnhub. Needs a free key. Press the knob for the next one.",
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
      "type": "dropDownList",
      "title": "My stocks",
      "state": "list",
      "dataset": "stocks",
      "buttonLabel": "Add or remove stocks",
      "allowOther": "Another symbol, for example SONY",
      "maxItems": 30,
      "itemTapCommand": { "app_command": 0, "args": ["symbol"] },
      "command": { "app_command": 1, "args": ["list"] }
    },
    {
      "type": "switch",
      "title": "Move through my stocks by itself",
      "state": "cycle",
      "default": true,
      "command": { "app_command": 2, "args": ["cycle"] }
    },
    {
      "type": "slider",
      "title": "Time for each",
      "state": "seconds",
      "min": 10,
      "max": 300,
      "step": 10,
      "default": 30,
      "suffix": "seconds",
      "command": { "app_command": 3, "args": ["seconds"] }
    },
    {
      "type": "textField",
      "title": "API key",
      "state": "hasKey",
      "obscureText": true,
      "maxLength": 200,
      "emptyHint": "Paste the key here",
      "filledHint": "Saved. Paste a new key to replace it.",
      "command": { "app_command": 4, "args": ["key"] }
    },
    {
      "type": "richTextBlock",
      "title": "Where to get the key",
      "blocks": [
        {
          "type": "bullet",
          "spans": [
            { "text": "Open an account at " },
            { "text": "finnhub.io", "link": "https://finnhub.io/register" }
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
    { "when": {"app_command": 0}, "text": "Showing it" },
    { "when": {"app_command": 1}, "text": "List saved" },
    { "when": {"app_command": 4}, "text": "Key saved" }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "stocks": [
      { "name": "Apple (AAPL)", "value": "AAPL" },
      { "name": "Microsoft (MSFT)", "value": "MSFT" },
      { "name": "Nvidia (NVDA)", "value": "NVDA" },
      { "name": "Amazon (AMZN)", "value": "AMZN" },
      { "name": "Alphabet (Google) (GOOG)", "value": "GOOG" },
      { "name": "Meta (META)", "value": "META" },
      { "name": "Tesla (TSLA)", "value": "TSLA" },
      { "name": "Berkshire Hathaway (BRK.B)", "value": "BRK.B" },
      { "name": "Broadcom (AVGO)", "value": "AVGO" },
      { "name": "AMD (AMD)", "value": "AMD" },
      { "name": "Intel (INTC)", "value": "INTC" },
      { "name": "Netflix (NFLX)", "value": "NFLX" },
      { "name": "Adobe (ADBE)", "value": "ADBE" },
      { "name": "Salesforce (CRM)", "value": "CRM" },
      { "name": "Oracle (ORCL)", "value": "ORCL" },
      { "name": "IBM (IBM)", "value": "IBM" },
      { "name": "Cisco (CSCO)", "value": "CSCO" },
      { "name": "Qualcomm (QCOM)", "value": "QCOM" },
      { "name": "Texas Instruments (TXN)", "value": "TXN" },
      { "name": "Micron (MU)", "value": "MU" },
      { "name": "Shopify (SHOP)", "value": "SHOP" },
      { "name": "Uber (UBER)", "value": "UBER" },
      { "name": "Airbnb (ABNB)", "value": "ABNB" },
      { "name": "PayPal (PYPL)", "value": "PYPL" },
      { "name": "Block (XYZ)", "value": "XYZ" },
      { "name": "Coinbase (COIN)", "value": "COIN" },
      { "name": "Palantir (PLTR)", "value": "PLTR" },
      { "name": "Spotify (SPOT)", "value": "SPOT" },
      { "name": "JPMorgan Chase (JPM)", "value": "JPM" },
      { "name": "Bank of America (BAC)", "value": "BAC" },
      { "name": "Wells Fargo (WFC)", "value": "WFC" },
      { "name": "Goldman Sachs (GS)", "value": "GS" },
      { "name": "Morgan Stanley (MS)", "value": "MS" },
      { "name": "Visa (V)", "value": "V" },
      { "name": "Mastercard (MA)", "value": "MA" },
      { "name": "American Express (AXP)", "value": "AXP" },
      { "name": "Johnson & Johnson (JNJ)", "value": "JNJ" },
      { "name": "Pfizer (PFE)", "value": "PFE" },
      { "name": "Moderna (MRNA)", "value": "MRNA" },
      { "name": "Eli Lilly (LLY)", "value": "LLY" },
      { "name": "UnitedHealth (UNH)", "value": "UNH" },
      { "name": "Coca-Cola (KO)", "value": "KO" },
      { "name": "PepsiCo (PEP)", "value": "PEP" },
      { "name": "McDonald's (MCD)", "value": "MCD" },
      { "name": "Starbucks (SBUX)", "value": "SBUX" },
      { "name": "Nike (NKE)", "value": "NKE" },
      { "name": "Walmart (WMT)", "value": "WMT" },
      { "name": "Costco (COST)", "value": "COST" },
      { "name": "Target (TGT)", "value": "TGT" },
      { "name": "Home Depot (HD)", "value": "HD" },
      { "name": "Disney (DIS)", "value": "DIS" },
      { "name": "Boeing (BA)", "value": "BA" },
      { "name": "Ford (F)", "value": "F" },
      { "name": "General Motors (GM)", "value": "GM" },
      { "name": "Toyota (TM)", "value": "TM" },
      { "name": "Exxon Mobil (XOM)", "value": "XOM" },
      { "name": "Chevron (CVX)", "value": "CVX" },
      { "name": "Caterpillar (CAT)", "value": "CAT" },
      { "name": "General Electric (GE)", "value": "GE" },
      { "name": "AT&T (T)", "value": "T" },
      { "name": "Verizon (VZ)", "value": "VZ" },
      { "name": "Alibaba (BABA)", "value": "BABA" },
      { "name": "TSMC (TSM)", "value": "TSM" }
    ]
  }
}
)json";

#endif
