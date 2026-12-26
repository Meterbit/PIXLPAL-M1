/**
 * @file cryptoStats_ui.h
 * @brief The Crypto app's controls on the web page.
 *
 * A coin's value is "CoinCap id:symbol".
 */
#ifndef CRYPTO_STATS_UI_H
#define CRYPTO_STATS_UI_H

static const char* manifest = R"json(
{
  "name": "Crypto",
  "about": "Prices of the coins you choose, from CoinCap. Needs a free key. Press the knob for the next one.",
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
      "title": "My coins",
      "state": "list",
      "dataset": "coins",
      "buttonLabel": "Add or remove coins",
      "allowOther": "Another coin as id:SYMBOL, for example dash:DASH",
      "maxItems": 30,
      "itemTapCommand": { "app_command": 0, "args": ["coin"] },
      "command": { "app_command": 1, "args": ["list"] }
    },
    {
      "type": "switch",
      "title": "Move through my coins by itself",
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
            { "text": "pro.coincap.io", "link": "https://pro.coincap.io/dashboard" }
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
    "coins": [
      { "name": "Bitcoin (BTC)", "value": "bitcoin:BTC" },
      { "name": "Ethereum (ETH)", "value": "ethereum:ETH" },
      { "name": "Tether (USDT)", "value": "tether:USDT" },
      { "name": "BNB (BNB)", "value": "binance-coin:BNB" },
      { "name": "Solana (SOL)", "value": "solana:SOL" },
      { "name": "USD Coin (USDC)", "value": "usd-coin:USDC" },
      { "name": "XRP (XRP)", "value": "xrp:XRP" },
      { "name": "Dogecoin (DOGE)", "value": "dogecoin:DOGE" },
      { "name": "Cardano (ADA)", "value": "cardano:ADA" },
      { "name": "TRON (TRX)", "value": "tron:TRX" },
      { "name": "Avalanche (AVAX)", "value": "avalanche:AVAX" },
      { "name": "Chainlink (LINK)", "value": "chainlink:LINK" },
      { "name": "Polkadot (DOT)", "value": "polkadot:DOT" },
      { "name": "Litecoin (LTC)", "value": "litecoin:LTC" },
      { "name": "Bitcoin Cash (BCH)", "value": "bitcoin-cash:BCH" },
      { "name": "Stellar (XLM)", "value": "stellar:XLM" },
      { "name": "Uniswap (UNI)", "value": "uniswap:UNI" },
      { "name": "Monero (XMR)", "value": "monero:XMR" },
      { "name": "Ethereum Classic (ETC)", "value": "ethereum-classic:ETC" },
      { "name": "Cosmos (ATOM)", "value": "cosmos:ATOM" },
      { "name": "Filecoin (FIL)", "value": "filecoin:FIL" },
      { "name": "VeChain (VET)", "value": "vechain:VET" },
      { "name": "Algorand (ALGO)", "value": "algorand:ALGO" },
      { "name": "Internet Computer (ICP)", "value": "internet-computer:ICP" }
    ]
  }
}
)json";

#endif
