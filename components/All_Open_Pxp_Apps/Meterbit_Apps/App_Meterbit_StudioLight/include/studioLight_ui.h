/**
 * @file studioLight_ui.h
 * @brief The Studio Light's controls on the web page.
 */
#ifndef STUDIO_LIGHT_UI_H
#define STUDIO_LIGHT_UI_H

static const char* manifest = R"json(
{
  "name": "Studio Light",
  "about": "Turns the whole panel into a coloured light.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "radioGroup",
      "title": "Light",
      "state": "mode",
      "default": 0,
      "options": [
        { "label": "One color (the first)", "value": 0 },
        { "label": "Two halves (the first two)", "value": 1 },
        { "label": "Change through all five", "value": 2 }
      ],
      "command": { "app_command": 2, "args": ["lightMode"] }
    },
    {
      "type": "colorList",
      "title": "Colors",
      "state": "colors",
      "items": [
        { "id": "0", "label": "First", "default": "0xFFFFFFFF" },
        { "id": "1", "label": "Second", "default": "0xFF800080" },
        { "id": "2", "label": "Third", "default": "0xFF00FF00" },
        { "id": "3", "label": "Fourth", "default": "0xFFFFFF00" },
        { "id": "4", "label": "Fifth", "default": "0xFF0000FF" }
      ],
      "onChange": {
        "command": { "app_command": 0, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
    },
    {
      "type": "slider",
      "title": "Brightness",
      "state": "brightness",
      "min": 2,
      "max": 100,
      "default": 50,
      "suffix": "%",
      "command": { "app_command": 1, "args": ["value"] }
    },
    {
      "type": "slider",
      "title": "Time for each color",
      "state": "seconds",
      "min": 1,
      "max": 120,
      "default": 10,
      "suffix": "seconds",
      "command": { "app_command": 3, "args": ["seconds"] }
    }
  ]
}
)json";

#endif
