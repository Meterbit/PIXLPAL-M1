/**
 * @file internetRadio_ui.h
 * @brief The Internet Radio app's controls on the web page.
 *
 * A station's value is "Name|stream address". Add yours to the list, and use a stream's own address
 * (often MP3 or AAC), not the station's web page.
 */
#ifndef INTERNET_RADIO_UI_H
#define INTERNET_RADIO_UI_H

static const char* manifest = R"json(
{
  "name": "Internet Radio",
  "about": "Plays radio stations from the internet. The knob sets the volume.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "writeup",
      "title": "Now playing",
      "state": "status",
      "body": "..."
    },
    {
      "type": "dropDownTextField",
      "title": "Station",
      "state": "station",
      "dataset": "stations",
      "defaultValue": "Naija Hits|https://stream.zeno.fm/thbqnu2wvmzuv",
      "command": { "app_command": 0, "args": ["station"] }
    },
    {
      "type": "textField",
      "title": "Or the address of another stream",
      "state": "link",
      "maxLength": 400,
      "emptyHint": "http://...",
      "buttonLabel": "Play",
      "command": { "app_command": 1, "args": ["link"] }
    },
    {
      "type": "slider",
      "title": "Volume",
      "state": "volume",
      "min": 0,
      "max": 21,
      "step": 1,
      "default": 10,
      "suffix": "",
      "command": { "app_command": 2, "args": ["volume"] }
    }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "stations": [
      { "name": "Naija Hits", "value": "Naija Hits|https://stream.zeno.fm/thbqnu2wvmzuv" },
      {
        "name": "BBC World Service",
        "value": "BBC World Service|http://stream.live.vc.bbcmedia.co.uk/bbc_world_service"
      },
      { "name": "Classic FM", "value": "Classic FM|http://media-ice.musicradio.com/ClassicFMMP3" },
      { "name": "Radio Paradise", "value": "Radio Paradise|http://stream.radioparadise.com/mp3-128" },
      { "name": "Radio Swiss Jazz", "value": "Radio Swiss Jazz|http://stream.srg-ssr.ch/m/rsj/mp3_128" }
    ]
  }
}
)json";

#endif
