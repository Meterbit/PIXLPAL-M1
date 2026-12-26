/**
 * @file bigClock_ui.h
 * @brief The Big Clock's name and its controls on the web page.
 */
#ifndef BIG_CLOCK_UI_H
#define BIG_CLOCK_UI_H

static const char* manifest = R"json(
{
  "name": "Big Clock",
  "about": "The time as large as the panel allows, to read from across the room. The time zone is in Settings.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "switch",
      "title": "24 hours",
      "state": "hours24",
      "default": false,
      "command": { "app_command": 0, "args": ["hours24"] }
    },
    {
      "type": "switch",
      "title": "Line that fills with the seconds",
      "state": "secondsLine",
      "default": true,
      "command": { "app_command": 1, "args": ["secondsLine"] }
    },
    {
      "type": "colorList",
      "title": "Clock colors (also used by the status bar)",
      "state": "clockColors",
      "items": [
        { "id": "hourMin", "label": "Hours and minutes", "default": "0xFFFFFF66" },
        { "id": "seconds", "label": "Seconds", "default": "0xFFFFFF66" },
        { "id": "amPm", "label": "AM and PM", "default": "0xFFFFFFFF" },
        { "id": "weekday", "label": "Day of the week", "default": "0xFFFFFFFF" },
        { "id": "date", "label": "Date", "default": "0xFFFFFFFF" }
      ],
      "onChange": {
        "command": { "app_command": 2, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
    },
    {
      "type": "richTextBlock",
      "title": "On the device",
      "blocks": [ { "type": "paragraph", "text": "Press the knob to change between 12 and 24 hours. Turn it to change the brightness." } ]
    }
  ]
}
)json";

#endif
