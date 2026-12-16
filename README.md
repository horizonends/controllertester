# ashorizonends.com Controller Tester

**[Download Controller Tester v1.1.1 for PS2](https://github.com/horizonends/controllertester/releases/download/v1.1.1/controllertester-1.1.1.elf)** · [Release notes](https://github.com/horizonends/controllertester/releases/tag/v1.1.1)

![Controller Tester running in PCSX2](screenshot.png)

PS2 ELF (`controllertester-<version>.elf`, e.g. `controllertester-1.1.1.elf`) for testing PlayStation 1 Original / Dual Analog / DualShock 1 and PlayStation 2 DualShock 2 controllers.

Each port (**1A** and **2A**) detects the connected controller. The drawing follows stick movement and button presses. Each shoulder button lights independently. Digital inputs read **0** or **255** and pressure-sensitive inputs can show values in between.

## Analog mode

On a compatible controller, press **ANALOG** to switch modes. The port heading and red LED show the current mode. With analog off, the stick coordinates disappear and the L3 and R3 rows show dashes. Switching back on restores the sticks and requests pressure readings again on a DualShock 2.

Compare [all buttons released](docs/buttons-released.png) and [all buttons pressed](docs/buttons-pressed.png). Both PCSX2 demo screenshots show analog mode on the left and digital mode on the right.

## Credits

This remake stands on the work of two earlier pad testers:

- **jbit** ([ps2dev.org](https://www.ps2dev.org) / #ps2dev) — original [PS2 Controller Tester](https://www.psx-place.com/threads/ps2-controller-tester-by-jbit.19086/) ([ConsoleMods](https://consolemods.org/wiki/PS2:PS2_Controller_Tester), [Internet Archive](https://archive.org/details/padtest_202111)). Dual-port layout, 0–255 readouts, and the Triangle + stick / D-pad rumble flow follow that program.
- **ShendoXT** — [padtest](https://github.com/ShendoXT/padtest) for PlayStation 1. The live controller outline / highlight approach takes cues from that UI.

## Display

Output is 480i at 60 Hz (NTSC timing) on every console region. Set the TV to wide / full mode or select **16:9** in PCSX2. On a 4:3 screen the picture looks narrow. For sharper lettering in PCSX2, set Bilinear Filtering to **Bilinear (Sharp)** in the display settings.

Run `python3 tools/gen_assets.py` to regenerate the artwork and check for overlapping buttons. This requires NumPy, Pillow and the DejaVu Sans fonts, including Condensed Bold. A normal build uses the committed textures in `ps2/src/assets/`.

## PCSX2 on Linux

After building the live ELF, run `python3 tools/preview_pcsx2.py` with `pcsx2` or `pcsx2-qt` on your PATH. The launcher uses your configured BIOS and pad bindings in a temporary setup. It sets 16:9 and sharp scaling, disables audio and memory cards, and maps **B** to ANALOG and **V** to the half-pressure modifier for port 1. Close PCSX2 to discard the temporary setup.

Hold **V** and press a pressure-sensitive button to compare modes. With the preview keyboard bindings, a half press reads about **127** in analog mode and **255** in digital mode.

## Vibration

Hold **Triangle** while using either control.

- Move the **left stick down** to set the strong motor (96 levels, **0–95**). Release to center, then push **down again** to turn it off.
- Press **D-pad down** to toggle the weak motor on/off (same press turns it off).

## Exit

Hold **SELECT + START** for about one second (progress bar appears). Works from either port. Returns to the **Free McBoot** browser.

## Build

Sources live under `ps2/`. Requires [ps2dev](https://github.com/ps2dev/ps2dev) (ps2sdk + gsKit). With Podman/Docker:

```bash
cd /path/to/controllertester
podman run --rm -v "$(pwd):/src:Z" -w /src/ps2 ghcr.io/ps2dev/ps2dev:latest sh -c '
  apk add --no-cache make >/dev/null
  export PS2DEV=/usr/local/ps2dev PS2SDK=/usr/local/ps2dev/ps2sdk
  export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2SDK/bin"
  make
'
```

Produces `ps2/controllertester-1.1.1.elf` from the root `VERSION` file. Override with `make VERSION=1.2.3` if needed.

### Screenshot builds

From `ps2/`, run `make DEMO=3` or `make DEMO=4` for matched views with analog on at the left and off at the right. Mode 3 releases all buttons. Mode 4 presses every available button. Mode 1 shows displaced sticks and a digital pad, while mode 2 shows partial pressures and an empty port. These builds use synthetic inputs and have a separate `-demoN.elf` filename so the live tester stays intact.

## Run

Copy `ps2/controllertester-<version>.elf` to USB or Memory Card and launch with uLaunchELF / Free McBoot, or load it in PCSX2.
