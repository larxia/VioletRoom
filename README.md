# VioletRoom

Custom DX7 firmware for the M-VAVE FM-1 synthesizer.

Built on [foma](https://github.com/patrickchristianandrews/foma).

## Features

- **DX7 Engine** — 6-operator FM synthesis, 32 algorithms, 8-voice polyphony
- **32 Original Patches** — VioletRoom sound bank embedded in firmware
- **Chord Engine** — 12 chord types (Maj, Min, 7, Maj7, Min7, Dim, Aug, Sus2, Sus4, Add9, Min9, Maj9) with inversions
- **Arpeggiator** — Up, Down, Up/Down, Random modes with variable tempo and octave range
- **Violet UI** — Custom violet-themed interface on the FM-1's 240x240 LCD
- **MIDI** — USB and TRS MIDI input

## Patches

| # | Name | # | Name |
|---|------|---|------|
| 01 | Violet EP | 17 | Soft Laser |
| 02 | Halo Tine | 18 | Dew Drop |
| 03 | Lilac Felt | 19 | Pool Light |
| 04 | Pearl Keys | 20 | Palm Wire |
| 05 | Wet Glass | 21 | Ice Petal |
| 06 | Satin Wurl | 22 | Rain Bell |
| 07 | Slow Bloom | 23 | Low Tide |
| 08 | Deep Pool | 24 | Ink Sub |
| 09 | Blue Haze | 25 | Rubber FM |
| 10 | After Rain | 26 | Jet Bass |
| 11 | Night Silk | 27 | Melt Bass |
| 12 | Orbit Fog | 28 | Plum Bass |
| 13 | Slipstream | 29 | Dust Cone |
| 14 | Velvet Vox | 30 | Wire Bass |
| 15 | Gouyad Air | 31 | Soft Volt |
| 16 | Neon Reed | 32 | Deep End |

## Controls

- **Keys** — Play notes (C3-C5)
- **Left Knob** — Scroll patches / adjust settings per page
- **Right Knob** — Navigate pages (Play, Patches, Chords, Arp, Detail)
- **Left Knob Push** — Select / confirm
- **Left Knob Hold** — Save settings to flash
- **Play Button** — Toggle arpeggiator

## Building

This firmware is built using the foma platform. First, set up the project:

```bash
# Clone foma template and replace src/
git clone https://github.com/patrickchristianandrews/foma.git VioletRoom
cd VioletRoom
./fm1 new "VioletRoom" --identity VLTROOM1

# Copy VioletRoom source files
cp -r path/to/violetroom-firmware/src/* src/
cp path/to/violetroom-firmware/firmware.json .
```

Then build:

```bash
./fm1 build
```

The firmware will be at `build/VioletRoom-1.0.fwsc`.

### Development

```bash
./fm1 dev    # Build + serve emulator at localhost:8000
```

### GitHub Actions

Push to GitHub with the included workflow — Actions will build the `.fwsc` automatically. Tag a release (`v1.0`) to publish it.

## Install

1. Download `VioletRoom-1.0.fwsc` from [Releases](../../releases)
2. Connect your FM-1 via USB
3. Use the [web installer](web/index.html) or the FM-1 updater app
4. Select the `.fwsc` file and install

## License

Source code: MIT  
VioletRoom patches and UI design: Original work
