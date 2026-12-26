/**
 * @file calendarClock_ui.h
 * @brief The Calendar Clock's controls on the web page.
 */
#ifndef CALENDAR_CLOCK_UI_H
#define CALENDAR_CLOCK_UI_H

static const char* manifest = R"json(
{
  "name": "Calendar Clock",
  "about": "A large clock with the day and the date. The time zone is in Settings.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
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
