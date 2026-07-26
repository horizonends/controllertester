# ashorizonends.com Controller Tester

**Version:** [`VERSION`](VERSION) (current: **1.0.0**).

![Controller Tester running in PCSX2](screenshot.png)

PS2 ELF (`controllertester-<version>.elf`, e.g. `controllertester-1.0.0.elf`) for testing PlayStation 1 Original / Dual Analog / DualShock 1 and PlayStation 2 DualShock 2 controllers.

Each port/slot (**1A** / **2A**) auto-detects what is connected. Digital and analog inputs are shown on a **0–255** scale. The screen draws a cartoon DualShock with live button highlights; rumble and exit hints are shown on screen. The on-screen title shows the same version string baked in at build time.

## Credits

This remake stands on the work of two earlier pad testers:

- **jbit** ([ps2dev.org](https://www.ps2dev.org) / #ps2dev) — original [PS2 Controller Tester](https://www.psx-place.com/threads/ps2-controller-tester-by-jbit.19086/) ([ConsoleMods](https://consolemods.org/wiki/PS2:PS2_Controller_Tester), [Internet Archive](https://archive.org/details/padtest_202111)). Dual-port layout, 0–255 readouts, and the Triangle + stick / D-pad rumble flow follow that program.
- **ShendoXT** — [padtest](https://github.com/ShendoXT/padtest) for PlayStation 1. The live controller outline / highlight approach takes cues from that UI.

## Vibration

Hold **Triangle**, then:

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

Produces `ps2/controllertester-1.0.0.elf` from the root `VERSION` file. Override with `make VERSION=1.2.3` if needed.

## Run

Copy `ps2/controllertester-<version>.elf` to USB or Memory Card and launch with uLaunchELF / Free McBoot, or load it in PCSX2.
