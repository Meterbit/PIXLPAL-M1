/**
 * @file pixelAnimClock_ui.h
 * @brief The Pixel Animation Clock's controls on the web page.
 */
#ifndef PIXEL_ANIM_CLOCK_UI_H
#define PIXEL_ANIM_CLOCK_UI_H

static const char* manifest = R"json(
{
  "name": "Pixel Animation Clock",
  "about": "A clock beside a small animation, with a title of your own.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "textColorField",
      "title": "Title",
      "state": "title",
      "defaultText": "HAPPY HOME",
      "defaultColor": "0xFF000000",
      "maxLength": 199,
      "command": { "app_command": 2, "args": ["clockTitle", "color"] }
    },
    {
      "type": "colorList",
      "title": "Background",
      "state": "theme",
      "items": [
        { "id": "outer", "label": "Behind the title", "default": "0xFF008080" },
        { "id": "inner", "label": "Around the clock", "default": "0xFFFFFF00" }
      ],
      "onChange": {
        "command": { "app_command": 3, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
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
        "command": { "app_command": 0, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
    },
    { "type": "borderButton", "label": "Get the time again", "command": { "app_command": 1 } }
  ],
  "toasts": [
    { "when": { "app_command": 1 }, "text": "Asking for the time" }
  ]
}
)json";

#endif
