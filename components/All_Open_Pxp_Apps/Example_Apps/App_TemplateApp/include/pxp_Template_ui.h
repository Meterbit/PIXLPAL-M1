/**
 * @file pxp_Template_ui.h
 * @brief The template app's name and its controls on the web page. docs/controls.md lists every kind of control.
 */
#ifndef PXP_TEMPLATE_UI_H
#define PXP_TEMPLATE_UI_H

static const char* manifest = R"json(
{
  "name": "Example: Template",
  "about": "Shows your text and counts. Copy this app to start your own.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "textColorField",
      "title": "Text",
      "state": "title",
      "defaultText": "MY FIRST APP",
      "defaultColor": "0xFFFFFF00",
      "maxLength": 20,
      "command": { "app_command": 0, "args": ["text", "color"] }
    },
    {
      "type": "slider",
      "title": "Count every",
      "state": "seconds",
      "min": 1,
      "max": 30,
      "default": 1,
      "suffix": "seconds",
      "command": { "app_command": 1, "args": ["seconds"] }
    },
    { "type": "writeup", "title": "Counted so far", "state": "count", "body": "0" },
    { "type": "borderButton", "label": "Start again from 0", "command": { "app_command": 2 } }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Text saved" }
  ]
}
)json";

#endif
