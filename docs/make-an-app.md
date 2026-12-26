# Make your own app

An app is one folder with a few small files. It draws on the 128×64 panel, and it can have controls on the PIXLPAL's web page without you writing any HTML.

You need basic C++ and a computer that can already build and flash this project. The README explains how to set that up.

## 1. Copy the template

Copy the folder

`components/All_Open_Pxp_Apps/Example_Apps/App_TemplateApp`

to

`components/All_Open_Pxp_Apps/Meterbit_Apps/App_My_App`

Use your own name in place of `App_My_App`. No two app folders can have the same name.

Then rename the two code files, for example to `my_app.cpp` and `include/my_app_ui.h`, and use the new names in:

- `CMakeLists.txt`, after `SRCS`
- `my_app.cpp`, in the last `#include` line

There is no list of apps to add yours to. Every folder in `Meterbit_Apps` and `Example_Apps` is built by itself.

## 2. Give it a name and an ID

In `include/my_app_ui.h`, change the `name`, `about` and `author` at the top, and the name after `#ifndef` and `#define`.

In `my_app.cpp`, change this line:

```cpp
MTB_DEFINE_APP(myApp, Mtb_Applications_StatusBar, myApp_Task, 11, 1, 6144, manifest, ui_api, nullptr)
```

| Part | Meaning |
|---|---|
| `myApp` | The app's variable in your code |
| `Mtb_Applications_StatusBar` | Keeps the clock at the top. `Mtb_Applications_FullScreen` gives you the whole panel |
| `myApp_Task` | The function that runs your app |
| `11, 1` | The app's ID. **Every app needs its own.** Use 100 or more as the first number, for example `100, 1` |
| `6144` | Memory for the task's stack, in bytes. Use 8192 if your app gets data from the internet |
| `manifest, ui_api, nullptr` | The texts in `my_app_ui.h`: name, controls and lists. Use `nullptr` for those you do not have |

Also change `"templateApp"`, in both places, to a name of up to 15 letters. Your settings are saved under it.

## 3. Build, flash and look

In VS Code use the build and flash buttons, or in a terminal:

```
idf.py build flash monitor
```

If you have just added the folder, run `idf.py reconfigure` once first, so that the build finds it.

Open `http://pixlpal.local` on a phone or computer in the same Wi-Fi. Your app is in the list on the **Apps** page. Open it and tap **Show on the panel**.

## 4. Draw something

This is the heart of the template:

```cpp
while(THIS_APP_IS_ACTIVE == pdTRUE){
    THIS_APP->elementRefresh = false;
    draw(THIS_APP);
    if(mtb_App_Wait(THIS_APP, settings.seconds * 1000UL)) count++;
}
mtb_Delete_This_App(THIS_APP);
```

Put your drawing in `draw()`. The top left corner of the panel is 0, 0. With a status bar, the first 10 rows are taken.

These examples are short, and each one shows one thing. They are on the Apps page too:

| Example folder | Shows |
|---|---|
| `App_Example_Write_Text` | Fixed, centred, coloured and scrolling text |
| `App_Example_Draw_Shapes` | Lines, circles, triangles and movement |
| `App_Example_Draw_Local_Image` | PNG, SVG and GIF files from the device |
| `App_Example_Draw_Online_Image` | Pictures from the internet |
| `App_Example_Encoder_N_Beep` | The knob, its button, the buzzer and the light |
| `App_Example_NVS_Storage` | Remembering values when the power is off |
| `App_Example_Design_Mobile_UI` | Every control that the web page has |

## 5. Add a control

Say you want a switch that makes the text blink. It takes three steps.

**Describe it** in the `widgets` list in `my_app_ui.h`:

```json
{
  "type": "switch",
  "title": "Blink",
  "state": "blink",
  "default": false,
  "command": { "app_command": 3, "args": ["blink"] }
}
```

**Handle it** in `my_app.cpp`, after you have added `bool blink;` to `Settings_t`:

```cpp
static void setBlink(JsonDocument& command) {                   // app_command 3
    settings.blink = command["blink"] | false;
    settingsChanged();
}
```

Add the function to the end of the list, so that it is number 3 (the first one is 0):

```cpp
THIS_APP->mtb_App_Set_Command_Fns(setText, setSeconds, startAgain, setBlink);
```

An app can have up to 12 of these functions.

**Show its value.** Add this line to `showSettingsOnPage()`, so that the page always shows the real setting:

```cpp
myApp->mtb_App_Set_State("blink", settings.blink);
```

Now use `settings.blink` in `draw()`. As you have changed the struct, also change the name that the settings are saved under.

[controls.md](controls.md) lists every control.

## 6. Get data from the internet

```cpp
while(THIS_APP_IS_ACTIVE == pdTRUE){
    THIS_APP->elementRefresh = false;
    if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

    JsonDocument doc;
    int status = mtb_Get_Json("https://api.example.com/weather", doc);
    if(status == 200) mtb_App_Show_Message(THIS_APP, "TEMPERATURE", String(doc["temp"].as<float>(), 1).c_str());
    else mtb_App_Show_Message(THIS_APP, "NO DATA", "TRYING AGAIN SOON");

    mtb_App_Wait(THIS_APP, 60000);
}
```

`mtb_app_tools.h` has these functions and more: API keys, lists of headlines, volume and colours.

If your service needs a key, let people enter it on the web page with a `textField` that has `"obscureText": true`. Never put a key in your code or send it back to the page. Tell the page only whether there is one:

```cpp
myApp->mtb_App_Set_State("hasKey", settings.key[0] != 0);
```

## Rules that prevent most problems

1. **Use `mtb_App_Wait()` instead of a long `delay()`.** With `delay(15000)`, your app takes up to 15 seconds to react or to make room for the next app.
2. **Draw only in your app's own task.** Command and button functions run somewhere else. Let them change a setting and set `elementRefresh = true`.
3. **Set up before `mtb_App_Init()`:** load the settings, show them on the page and register your functions. Draw after it.
4. **Check what arrives.** Give each value a default and use `constrain()` and `strlcpy()`, as the template does.
5. **Do not save in a loop.** The flash memory wears out. Save when something changes.
6. **Leave the task only at its end.** `mtb_Delete_This_App()` must be the last line. The framework then releases your texts, lists and JSON by itself. Free what you made with `new` or `malloc()` before that line.
7. **Keep large data out of the stack.** Put `EXT_RAM_BSS_ATTR static` before large variables, which places them in the big external memory.

## If something goes wrong

| What you see | What to check |
|---|---|
| The app is not on the Apps page | Is `WHOLE_ARCHIVE` in its `CMakeLists.txt`? Did you run `idf.py reconfigure`? |
| "These apps have the same ID" on the Apps page | Two apps use the same ID. Give yours another one |
| "… is not valid JSON" on the app's page | Often a missing or extra comma in `my_app_ui.h` |
| "Control 2 (…): …" on the app's page | That control has a mistake. The text says which one |
| A control jumps back after you change it | Its function does not save the value, or `mtb_App_Set_State()` uses another name than `"state"` |
| A control does nothing | `app_command` must be the place of its function in the list, counted from 0, and `args` must be the name that the function reads |
| Settings look wrong after an update | You changed the struct. Save it under a new name |
| It restarts with "stack overflow" | Give the app a larger stack in `MTB_DEFINE_APP` |

`idf.py monitor` shows messages from the device. Print your own with `ESP_LOGI("My App", "count is %d", count);`.
