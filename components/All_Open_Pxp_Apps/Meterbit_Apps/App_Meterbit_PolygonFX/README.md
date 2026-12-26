# Currency Rates (Polygon FX)

Shows the latest exchange rate between two currencies, from [Polygon.io](https://polygon.io/), below the status bar.

Its settings are on the PIXLPAL's web page, under **Apps**: the currencies, how often to ask for the rate, and the API key. The app needs a key, which you can get from Polygon.io. A key that does not include live rates gets the previous day's closing rate.

The settings are stored on the device under the name `polygonFX`. The page is never sent the key.

## Files

- `polygonFX.cpp`: the app
- `include/polygonFX_ui.h`: its controls on the web page
