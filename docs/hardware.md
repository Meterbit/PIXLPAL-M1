# The Pixlpal-M1's hardware

This page is for people who want to build, repair or change an M1. The [schematic](../Pixlpal%20Schematic%20-%20BOM%20-%20Enclosure%20files/Pixlpal_M1_Schematic.pdf) (revision 9.0) is the reference. Some labels inside the board layout file are [out of date](#old-labels-in-the-layout). If you find another difference, please open an issue.

## Files

They are in [Pixlpal Schematic - BOM - Enclosure files](../Pixlpal%20Schematic%20-%20BOM%20-%20Enclosure%20files).

| File | Contents |
|---|---|
| `Pixlpal_M1_Editable_Schematic.json` | The schematic, as an editable EasyEDA Standard file |
| `Pixlpal_M1_Schematic.pdf` | The schematic, best for printing and zooming |
| `Pixlpal-M1 Schematic.png` | The same as a picture |
| `PIXLPAL_M1_BOM.csv` | The parts list, with manufacturer and supplier part numbers. Separated by tabs, in UTF-16: open it in a spreadsheet program, as GitHub can't show it |
| `PIXLPAL_M1_PCB_LAYOUT.json` | The circuit board layout, as an editable EasyEDA Standard file: two layers, about 102 × 43 mm |
| `PIXLPAL-M1 ACRYLIC SHEETS (LIGHTBURN).zip` | Laser cutting files for LightBurn (`.lbrn2`): front and back frame, sides, top, bottom and leg stands |
| `Pixlpal-M1 3D printed Edges.step` | The edges of the enclosure, for a 3D printer |
| `LICENSE` | The licence of the hardware files |

To change the board, open the schematic and the layout in the Standard edition of [EasyEDA](https://easyeda.com). To have it made, export the Gerber files from there. Order parts from `PIXLPAL_M1_BOM.csv`, not from a list exported from the layout: see [old labels in the layout](#old-labels-in-the-layout).

## The microcontroller

The M1 uses an ESP32-S3 with **16 MB of quad flash and 8 MB of octal PSRAM (N16R8)**, for example the ESP32-S3-WROOM-1-N16R8. The firmware is set up for it.

**Do not order the ESP32-S3-WROOM-2-N32R8V (LCSC C3021270)**, which some labels in the EasyEDA files still name. That module has octal flash, which needs other flash settings in `sdkconfig`, and this project has not been tested with it.

## Old labels in the layout

These labels don't change the copper or the footprints, but they do end up in a parts list exported from EasyEDA.

| Part | Label in the board layout | Correct part |
|---|---|---|
| U1 | ESP32-S3-WROOM-2-N32R8V | An N16R8 module, see [above](#the-microcontroller). The editable schematic shows the right name but still has the old order code in the part's properties |
| R1, R2 | 1 kΩ | 91 Ω |
| R3 | 1 kΩ | 150 Ω |

## Parts

Taken from the schematic.

| Reference | Quantity | Part |
|---|---|---|
| U1 | 1 | ESP32-S3 module, N16R8, for example ESP32-S3-WROOM-1-N16R8 |
| – | 1 | RGB LED matrix panel, 128×64, HUB75E |
| J1 | 1 | Female header 2×8, 2.54 mm, for the panel's data |
| CN3 | 1 | VH3.96 connector, 4 pins, for 5 V and ground |
| U3 | 1 | PH2.0 connector, 6 pins, BX-PH2.0-6PWZ |
| U7 | 1 | 3.3 V regulator MIC5219-3.3YM5 |
| U10 | 1 | INMP441 I2S microphone module |
| U12 | 1 | PCM5102A I2S DAC module |
| J2 | 1 | Audio jack PJ-313D |
| USB1 | 1 | USB 2.0 type A socket |
| SW2 | 1 | Rotary encoder with button PEC11R-4015F-S0024 |
| U2 | 1 | Push button 6×6×5 mm, for reset |
| LED1 | 1 | RGB LED, 5 mm, common anode |
| BZ1 | 1 | Active buzzer TMB12A03 |
| Q3 | 1 | Transistor S8050 |
| D1 | 1 | Diode 1N4148W |
| P1 | 1 | Female header 1×6, 2.54 mm, for serial programming |
| R1, R2 | 2 | 91 Ω |
| R3 | 1 | 150 Ω |
| R4, R7 | 2 | 5.1 kΩ |
| R5 | 1 | 10 kΩ |
| R6 | 1 | 1 kΩ |
| C1, C2, C10, C12, C13 | 5 | 0.1 µF |
| C3, C4 | 2 | 22 nF |
| C18 to C21 | 4 | 470 µF |
| C23 | 1 | 220 µF |
| PTH1, PTH3 to PTH5, P+, P- | 6 | SMTSO-M3-7ET threaded spacers for M3 screws. P+ and P- also carry 5 V and ground |

## Pins

| ESP32-S3 pin | Goes to |
|---|---|
| 4, 5, 6 | Panel R1, G1, B1 |
| 7, 15, 16 | Panel R2, G2, B2 |
| 18, 8, 9, 10, 17 | Panel A, B, C, D, E |
| 11, 12, 13 | Panel CLK, LAT, OE |
| 39, 40, 41 | DAC bit clock, data, word clock |
| 21, 14, 47 | Microphone bit clock, data, word clock |
| 0 | The knob's button. Held down while the board starts, it starts the ESP32-S3's download mode |
| 45, 46 | The knob's rotation |
| 48 | Buzzer |
| 3, 42, 38 | Status LED red, green, blue. A low level turns it on |
| 19, 20 | USB D- and D+ |
| 43, 44 | Serial TX and RX, on header P1 |

If your board has other pins, change them here:

| Pins | File |
|---|---|
| Panel | `components/meterbit_graphics/mtb_graphics.cpp`, in `mtb_Init_Led_Matrix_Panel()` |
| Status LED | The same file, near the top, and `include/mtb_graphics.h` |
| Buzzer | `components/meterbit_graphics/include/mtb_graphics.h` |
| DAC | `components/meterbit_audio/include/mtb_audio.h` |
| Microphone | `components/meterbit_audio/include/microphone.h` |
| Knob | `components/meterbit_system/mtb_system.cpp` |

The panel's type is also set in `mtb_Init_Led_Matrix_Panel()`: a generic driver chip and standard two-scan wiring. If your panel shows a scrambled picture, try other values of `scan_wiring` and `shift_driver` there.
