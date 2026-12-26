/**
 * @file exampleUI_Design_Components.h
 * @brief The example app's controls: one of every kind that the web page can show.
 *
 * Copy the ones you need into your own app. Each control names:
 *   - "command": the message it sends. "app_command": 3 runs the fourth function given to
 *     mtb_App_Set_Command_Fns(), and "args" names the values that the function reads.
 *   - "state": the value it shows. The app sets it with mtb_App_Set_State("name", value).
 *     Until the app sets it, the control shows its "default".
 */
#ifndef EXAMPLE_DESIGN_UI_COMP_H
#define EXAMPLE_DESIGN_UI_COMP_H

static const char* manifest = R"json(
{
  "name": "Example: Every control",
  "about": "Shows every control that an app can have on this page. Change one and watch the panel.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "colorList",
      "title": "Colors",
      "state": "colors",
      "items": [
        { "id": "text", "label": "Text", "default": "0xFFFFFFFF" },
        { "id": "accent", "label": "Accent", "default": "0xFFFF6600" }
      ],
      "onChange": {
        "command": { "app_command": 0, "args": ["id", "value"] },
        "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
      }
    },
    {
      "type": "textColorField",
      "title": "Title",
      "state": "title",
      "defaultText": "HELLO",
      "defaultColor": "0xFFFFFF00",
      "maxLength": 20,
      "command": { "app_command": 1, "args": ["text", "color"] }
    },
    {
      "type": "switch",
      "title": "Blink the title",
      "state": "blink",
      "default": false,
      "command": { "app_command": 2, "args": ["blink"] }
    },
    {
      "type": "slider",
      "title": "Bar length",
      "state": "bar",
      "min": 0,
      "max": 100,
      "step": 5,
      "default": 50,
      "suffix": "%",
      "command": { "app_command": 3, "args": ["bar"] }
    },
    {
      "type": "radioGroup",
      "title": "Shape",
      "state": "shape",
      "default": 0,
      "options": [
        { "label": "Circle", "value": 0 },
        { "label": "Square", "value": 1 }
      ],
      "command": { "app_command": 4, "args": ["shape"] }
    },
    {
      "type": "dropDownTextField",
      "title": "Shape size",
      "state": "size",
      "dataset": "sizes",
      "defaultValue": 6,
      "command": { "app_command": 5, "args": ["size"] }
    },
    {
      "type": "dropDownList",
      "title": "Fruit",
      "state": "fruit",
      "dataset": "fruit",
      "buttonLabel": "Add or remove fruit",
      "itemTapCommand": { "app_command": 6, "args": ["fruit"] },
      "command": { "app_command": 7, "args": ["fruitList"] }
    },
    {
      "type": "textField",
      "title": "API key (try any text)",
      "state": "hasKey",
      "obscureText": true,
      "maxLength": 40,
      "emptyHint": "Paste the key here",
      "filledHint": "Saved. Type a new key to replace it.",
      "command": { "app_command": 8, "args": ["key"] }
    },
    { "type": "borderButton", "label": "Beep", "command": { "app_command": 9 } },
    {
      "type": "writeup",
      "title": "Text from the app",
      "state": "message",
      "body": "The app can change this text while it runs."
    },
    {
      "type": "richTextBlock",
      "title": "Help text",
      "blocks": [
        { "type": "paragraph", "text": "Use a block like this to explain your app." },
        { "type": "bullet", "text": "It can have points" },
        { "type": "bullet", "spans": [ { "text": "and " }, { "text": "links", "link": "https://github.com/Meterbit/PIXLPAL-M1" } ] },
        { "type": "note", "text": "And notes in smaller text." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 1 }, "text": "Title changed" },
    { "when": { "app_command": 8 }, "text": "Key saved" },
    { "when": { "app_command": 9 }, "text": "Beep!" }
  ]
}
)json";

static const char* ui_data = R"json(
{
  "datasets": {
    "sizes": [
      { "name": "Small", "value": 3 },
      { "name": "Medium", "value": 6 },
      { "name": "Large", "value": 9 }
    ],
    "fruit": [
      { "name": "Apple", "value": "APPLE" },
      { "name": "Banana", "value": "BANANA" },
      { "name": "Mango", "value": "MANGO" },
      { "name": "Orange", "value": "ORANGE" },
      { "name": "Pawpaw", "value": "PAWPAW" }
    ]
  }
}
)json";

#endif
