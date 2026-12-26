# Controls for the web page

An app describes its controls in JSON, and the PIXLPAL's web page builds them. [make-an-app.md](make-an-app.md) shows how to add one step by step. The app "Example: Every control" (`App_Example_Design_Mobile_UI`) has one of each kind to try and to copy from.

## The three texts

| Text | Contents | Needed |
|---|---|---|
| `manifest` | `name`, `about`, `author`, `version` | Yes |
| `ui_api` | `widgets`: the controls, from top to bottom. `toasts`: short messages after a command | Only for controls |
| `ui_data` | `datasets`: lists that controls offer | Only if a control uses one |

## What most controls have

| Name | Meaning |
|---|---|
| `type` | The kind of control. See below |
| `title` | The text above or next to it |
| `state` | The value it shows. The app sets it with `mtb_App_Set_State("name", value)` |
| `default` | What it shows until the app has set the value |
| `command` | What it sends. `app_command` is the place of your function in `mtb_App_Set_Command_Fns()`, counted from 0. `args` names the values that the function reads |

The kind of value matters. If a list has the value `5`, set the state to the number `5` and not to the text `"5"`.

## The controls

### switch

On or off. Sends and shows `true` or `false`.

```json
{
  "type": "switch",
  "title": "Blink",
  "state": "blink",
  "default": false,
  "command": { "app_command": 0, "args": ["blink"] }
}
```

### slider

A number. `suffix` is optional. `min`, `max` and `step` are 0, 100 and 1 if you leave them out. It sends the number when the person lets go.

```json
{
  "type": "slider",
  "title": "Speed",
  "state": "speed",
  "min": 1,
  "max": 10,
  "step": 1,
  "default": 5,
  "suffix": "seconds",
  "command": { "app_command": 1, "args": ["speed"] }
}
```

### radioGroup

One choice out of a few that are always visible.

```json
{
  "type": "radioGroup",
  "title": "Shape",
  "state": "shape",
  "default": 0,
  "options": [
    { "label": "Circle", "value": 0 },
    { "label": "Square", "value": 1 }
  ],
  "command": { "app_command": 2, "args": ["shape"] }
}
```

### dropDownTextField

One choice out of a longer list. The default is called `defaultValue` here. Use `options`, as above, or a `dataset`.

```json
{
  "type": "dropDownTextField",
  "title": "Country",
  "state": "country",
  "dataset": "countries",
  "defaultValue": "Ghana",
  "command": { "app_command": 3, "args": ["country"] }
}
```

### dropDownList

Several choices. It sends the whole list, for example `{"fruit": ["APPLE", "MANGO"]}`, and its state is a list too.

- `buttonLabel`: text of the button that opens the choices.
- `maxItems`: the most that can be chosen.
- `allowOther`: lets people type a value that is not in the list. Its text is the hint in the box.
- `itemTapCommand`: makes each chosen item a button that sends that one item. You can use it with or without `command`.

```json
{
  "type": "dropDownList",
  "title": "Fruit",
  "state": "fruit",
  "dataset": "fruit",
  "buttonLabel": "Add or remove fruit",
  "maxItems": 5,
  "allowOther": "Another fruit",
  "itemTapCommand": { "app_command": 4, "args": ["show"] },
  "command": { "app_command": 5, "args": ["fruit"] }
}
```

To set the state to a list:

```cpp
JsonDocument list;
list.to<JsonArray>();
list.add("APPLE");
list.add("MANGO");
myApp->mtb_App_Set_State("fruit", list);
```

### textField

A line of text with a button. `buttonLabel` is "Save" if you leave it out.

```json
{
  "type": "textField",
  "title": "Your name",
  "state": "name",
  "maxLength": 20,
  "emptyHint": "Type a name",
  "command": { "app_command": 6, "args": ["name"] }
}
```

For keys and passwords add `obscureText`. The page then never shows the value. Set the state to `true` if there is a key and to `false` if not, and the page shows the matching hint.

```json
{
  "type": "textField",
  "title": "API key",
  "state": "hasKey",
  "obscureText": true,
  "maxLength": 60,
  "emptyHint": "Paste the key here",
  "filledHint": "Saved. Type a new key to replace it.",
  "command": { "app_command": 7, "args": ["key"] }
}
```

### textColorField

A text and its colour, saved together. `args` needs two names.

```json
{
  "type": "textColorField",
  "title": "Title",
  "state": "title",
  "defaultText": "HELLO",
  "defaultColor": "0xFFFFFF00",
  "maxLength": 20,
  "command": { "app_command": 8, "args": ["text", "color"] }
}
```

Its state has two parts:

```cpp
myApp->mtb_App_Set_State("title", "text", String(settings.text));
myApp->mtb_App_Set_State("title", "color", mtb_Panel_Color565_To_Text(settings.color));
```

### colorList

One or more colours. The command is inside `onChange`, together with what to send: `{item.id}` becomes the `id` of the row and `{color.hexAARRGGBB}` its new colour.

```json
{
  "type": "colorList",
  "title": "Colors",
  "state": "colors",
  "items": [
    { "id": "text", "label": "Text", "default": "0xFFFFFFFF" },
    { "id": "line", "label": "Line", "default": "0xFFFF6600" }
  ],
  "onChange": {
    "command": { "app_command": 9, "args": ["id", "value"] },
    "args": { "id": "{item.id}", "value": "{color.hexAARRGGBB}" }
  }
}
```

Set the state of each row with its `id`:

```cpp
myApp->mtb_App_Set_State("colors", "text", mtb_Panel_Color565_To_Text(settings.textColor));
```

Colours are texts such as `0xFFFF6600`: `0xFF`, then red, green and blue. `mtb_Command_Color(command)` turns the `value` of a command into a colour for the panel.

### borderButton

A button. It has no state. `values` is optional and is sent along.

```json
{
  "type": "borderButton",
  "label": "Next picture",
  "values": { "step": 1 },
  "command": { "app_command": 10 }
}
```

### writeup

Text that the app can change while it runs, for example a status. `body` shows until the app sets the state.

```json
{
  "type": "writeup",
  "title": "Status",
  "state": "status",
  "body": "Starting..."
}
```

### richTextBlock

Help text that stays the same. A block is a `paragraph`, a `bullet` or a `note`. Links go in `spans` and must start with `http://` or `https://`.

```json
{
  "type": "richTextBlock",
  "title": "How to get a key",
  "blocks": [
    { "type": "bullet", "spans": [ { "text": "Sign up at " }, { "text": "example.com", "link": "https://example.com" } ] },
    { "type": "bullet", "text": "Paste the key above" },
    { "type": "note", "text": "The key stays on your device." }
  ]
}
```

## Lists in `ui_data`

An entry can be a plain value, or a name for people with a value for your code:

```json
{
  "datasets": {
    "countries": ["Ghana", "Kenya", "Nigeria"],
    "fruit": [
      { "name": "Apple", "value": "APPLE" },
      { "name": "Mango", "value": "MANGO" }
    ]
  }
}
```

## Messages after a command

The page says "Sent" after a command. To say something else, add `toasts` next to `widgets`:

```json
{
  "toasts": [
    { "when": { "app_command": 7 }, "text": "Key saved" }
  ]
}
```
