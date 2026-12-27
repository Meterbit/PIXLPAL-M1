# PIXLPAL – A Project by [Meterbit Cybernetics](https://meterbitcyb.com)

## Overview
Pixlpal is a smart AIoT desktop companion featuring an interactive 128×64 RGB LED matrix display.  
The **Pixlpal-M1** firmware is built on the **ESP-IDF** framework, combining ESP-IDF components, Arduino libraries, and custom applications for the ESP32-S3 SoC.  

Each application runs as a standalone **FreeRTOS** task and can be started and controlled from a web page that the Pixlpal itself hosts, on any phone or computer in the same Wi-Fi.  
The firmware demonstrates how to build network-enabled visual applications such as clocks, news, stock and crypto prices, live football, internet radio and a voice assistant.

<p align="center">
  <img src="Pixpal-Github.jpeg" alt="Pixlpal Cover Image">
</p>

---

## Key Features
- **Modular Application Framework** – Built on FreeRTOS tasks for easy expansion.
- **Flexible Library Integration** – Supports any Arduino library or ESP-IDF component.
- **Rich Graphics Capabilities** – Draw text, shapes, GIF, PNG, and SVG images.
- **Connectivity** – Wi-Fi for internet access, and a built-in web page for setup and app controls.
- **Audio Processing** – Microphone input and DAC audio output via I2S (`ESP32-audioI2S` by schreibfaul1).
- **USB Host** – Reads USB flash drives, and updates its firmware from one.
- **Rotary Encoder Control** – Multi-functional input (`ebtn` by saawsm).
- **MQTT Support** – Integrated via the `PicoMQTT` library by Mlesniew.

---

## Apps

| App | What it does | Needs |
|---|---|---|
| Calendar Clock | A large clock with the day and the date | – |
| Big Clock | The time as large as the panel allows | – |
| Pixel Animation Clock | A clock beside a small animation | – |
| World Clock | One city with its flag, or five cities at once | – |
| Stopwatch | Measures time, with laps | – |
| World Headlines | Top headlines from GNews | Key |
| US News | Top headlines from NewsAPI | Key |
| News Feeds | Headlines from news sites and any RSS feed | – |
| Stocks | Share prices from Finnhub | Key |
| Crypto | Coin prices from CoinCap | Key |
| Currency Rates | Exchange rates from Polygon.io | Key |
| Football | Live scores, matches and tables from API-Football | Key |
| Studio Light | Turns the panel into a coloured light | – |
| World Flags | Flags of the world | – |
| ChatGPT | Ask by voice, hear and read the answer | OpenAI key with credit |
| Digital Art | A gallery of pixel art, or pictures drawn by PixelLab from your words | Key only for PixelLab |
| Internet Radio | Radio stations from the internet | – |
| Audio Spectrum | Bars that dance to the sound around the device | – |

You enter a key once, on the app's page, and get it from the service itself. The other apps need no account. There is also a template and seven example apps for developers.

---

## Quick Start

You need a Pixlpal-M1, or the [hardware](docs/hardware.md) to build one, and a computer with Windows, macOS or Linux.

> **Warning: some boards are encrypted.** Older firmware turned on flash encryption, and this normal build does not start on such a board. To check, connect the board and run `espefuse.py --port PORT summary`, with your board's port in place of `PORT`. If `SPI_BOOT_CRYPT_CNT` shows `Disable`, the board is not encrypted and you can go on. If it shows `Enable`, read [sdkconfig.encryption](sdkconfig.encryption) first.

### 1. Install ESP-IDF

Install **ESP-IDF v5.5.3**, the version this project is tested with. The easiest way is the [ESP-IDF extension for VS Code](https://github.com/espressif/vscode-esp-idf-extension). There is also a [step-by-step guide](https://randomnerdtutorials.com/programming-esp32-esp-idf-vs-code/).

### 2. Get the code

```
git clone https://github.com/Meterbit/PIXLPAL-M1.git
```

### 3. Build and flash

Connect the M1 to your computer with a USB cable. In VS Code, open the project's folder and use the build and flash buttons at the bottom. Or, in an ESP-IDF terminal in that folder:

```
idf.py build flash monitor
```

The first build takes several minutes. It needs the internet, as it downloads some libraries.

### 4. Connect it to your Wi-Fi

1. The panel shows a QR code, a network name that starts with `PIXLPAL-` and its password. Scan the code with a phone, or join that network yourself.
2. If the setup page does not open by itself, open the address that the panel shows: `http://4.3.2.1`.
3. Choose your Wi-Fi network and enter its password. The M1 works with 2.4 GHz networks only.

### 5. Control it from a browser

1. Open `http://pixlpal.local` on a phone or computer in the same Wi-Fi. If that does not work, use the address that the panel shows.
2. The panel shows a PIN. Enter it on the page. You do this once for each browser.
3. Choose an app and tap **Show on the panel**.

### Update from a USB flash drive

1. Copy `build/PIXLPAL-M1.bin` to the top folder of a USB flash drive formatted as FAT32, and plug the drive into the M1.
2. Restart the M1. While the Pixlpal logo shows, press the knob once. Do not hold it down while the power comes on, as that starts the chip's download mode.
3. The panel shows the progress, and the M1 restarts when it is done.

---

## Limitations
- **Requires PSRAM** – The firmware is set up for an ESP32-S3 with 16 MB flash and 8 MB PSRAM (N16R8).
- **No Bluetooth** – The firmware does not use it. For wireless audio, connect a Bluetooth transmitter to the audio output.
- **2.4 GHz Wi-Fi only** – The ESP32-S3 has no 5 GHz radio.
- **No Battery Management** – It needs a 5 V supply.

---

## Planned Features / To-Do

These are good places to help. Please open an issue before you start on something large.

- Apps: weather, and Google and Outlook calendars.
- A music player for files on a USB flash drive.
- JPEG pictures.
- Vertical text scrolling.
- Home Assistant over MQTT.
- Matter, with the ESP Matter SDK.
- Neural networks on the device, with Espressif's `esp-nn`.

---

## Make Your Own App

An app is one folder with a few small files. It can have its own controls on the web page, and you do not need to write any HTML for them.

- [Make your own app](docs/make-an-app.md): copy the template, draw on the panel and add controls.
- [Controls for the web page](docs/controls.md): every control, with an example to copy.

The examples in `components/All_Open_Pxp_Apps/Example_Apps` are also on the Pixlpal's Apps page, where their names start with "Example".

New to FreeRTOS? Tutorials 1 to 8 of [this video series by Digi-Key](https://www.youtube.com/watch?v=F321087yYy4&list=PLXyB2ILBXW5FLc7j2hLcX6sAGbmH0JxX8) cover what this project uses.

---

## Hardware

[docs/hardware.md](docs/hardware.md) has the parts list, every pin and a description of the files for the enclosure. The files are in [Pixlpal Schematic - BOM - Enclosure files](Pixlpal%20Schematic%20-%20BOM%20-%20Enclosure%20files).

<p align="center">
  <a href="Pixlpal%20Schematic%20-%20BOM%20-%20Enclosure%20files/Pixlpal_M1_Schematic.pdf"><img src="Pixlpal%20Schematic%20-%20BOM%20-%20Enclosure%20files/Pixlpal-M1%20Schematic.png" alt="Pixlpal-M1 Schematic.png"></a>
</p>

---

## Contributing

Bug reports, new apps, corrections and ideas are all welcome. [CONTRIBUTING.md](CONTRIBUTING.md) explains how. Found a security problem? Please read [SECURITY.md](SECURITY.md) first.

---

## Support Pixlpal Project

We’re excited to officially announce that the Pixlpal AIoT Display has launched on Crowd Supply!

Pixlpal is now live on the crowdfunding platform, and you can support the project by becoming a backer. If you’d like to be part of this journey and help bring Pixlpal to more homes, workspaces, and maker communities, simply visit the campaign page here:

👉 https://www.crowdsupply.com/meterbit-cybernetics/pixlpal

Thank you for your support and for being part of the Pixlpal story! 🚀

## Licenses

- **Firmware:** our own code is under the [LGPL v3.0](LICENSE), which adds permissions to the [GPL v3.0](COPYING).
- **Hardware:** the [CERN-OHL-W v2](https://ohwr.org/cern_ohl_w_v2.txt).
- **Libraries:** those in `components` and `managed_components` keep their own licenses. Two of them, `ESP32-audioI2S` and `arduinoFFT`, are under the GPL v3.0. If you pass on the complete firmware, the terms of the GPL v3.0 therefore apply to it as a whole.
