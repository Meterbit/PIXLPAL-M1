# Contributing to Pixlpal

Thank you for helping. You do not need to be an expert: a clear bug report or a corrected sentence is useful too.

By taking part you agree to follow the [code of conduct](CODE_OF_CONDUCT.md).

## Ask or suggest

- **Questions and ideas:** [Discussions](https://github.com/Meterbit/PIXLPAL-M1/discussions)
- **Bugs:** [open an issue](https://github.com/Meterbit/PIXLPAL-M1/issues/new/choose). The form asks for what we need to find the cause.
- **Security problems:** do not open an issue. Follow [SECURITY.md](SECURITY.md).

## Make an app

This is the best way to start. An app is one folder, and nothing else in the project needs to change. [docs/make-an-app.md](docs/make-an-app.md) takes you through it, and [docs/controls.md](docs/controls.md) lists the controls for the web page.

An app that you want to add to this project should:

- have an ID that no other app uses. Use 100 or more as the first number
- work on the real panel, and stop quickly when another app is chosen
- say on its page what it needs, such as a key, and say so on the panel when that is missing
- use a service whose terms allow this

## Change the code

1. Fork the repository and make a branch from `main`.
2. Build and flash as the [README](README.md#quick-start) explains, with ESP-IDF v5.5.3.
3. Keep the change to one subject. Match the style of the code around it.
4. Test it on an M1 if you can. If you cannot, say so in the pull request, and someone else can.
5. Update the documents if people will notice the change.
6. Open a pull request. GitHub builds the firmware by itself, and that must pass.

For anything large, open an issue first, so that we can agree on it before you spend your time.

## Where things are

| Folder | Contents |
|---|---|
| `main` | Start of the firmware, and the files that go into the device's storage |
| `components/All_Open_Pxp_Apps` | The apps and the examples |
| `components/meterbit_engine` | Starts, stops and registers apps. Also helpers for apps |
| `components/meterbit_graphics` | Panel, text, shapes and pictures |
| `components/meterbit_web` | The web page and its interface |
| `components/meterbit_wifi` | Wi-Fi and the setup hotspot |
| `components/meterbit_audio` | Audio output and the microphone |
| `components/meterbit_system` | Time, storage of settings, buzzer, start-up |
| `components/meterbit_usb`, `meterbit_mqtt`, `meterbit_github` | USB drives, MQTT, downloads |
| other folders in `components`, and `managed_components` | Libraries by others. Please send fixes to their own projects first |

## Never share keys

- Your keys belong on the device's web page or in `components/meterbit_engine/include/my_secret_keys.h`, which Git ignores. Never put one in any other file.
- **Never share a firmware file that you built with your keys.** Anyone can read them out of it.
- Check your logs and screenshots before you post them.
- If a key does get out, revoke it at its service at once. Deleting it from Git is not enough.

### For maintainers: making a release

Build releases from a fresh clone. The build then creates `my_secret_keys.h` from the template, without any real keys:

```
git clone https://github.com/Meterbit/PIXLPAL-M1.git release
cd release
idf.py build
```

## Licenses

Your code will be under the project's [LGPL v3.0](LICENSE), and changes to the hardware files under the CERN-OHL-W v2. Only send work that is yours, or whose license allows this. Name the source and license of any code or picture by others.
