# ashorizonends.com Controller Tester

PS2 ELF (`controllertester.elf`) for testing PlayStation 1 Original / Dual Analog / DualShock 1 and PlayStation 2 DualShock 2 controllers.

Each port/slot (**1A** / **2A**) auto-detects what is connected. Digital and analog inputs are shown on a **0–255** scale. The screen draws a cartoon DualShock with live button highlights; rumble and exit hints are shown on screen.

Full credit to **jbit** of [ps2dev.org](https://www.ps2dev.org) / #ps2dev for the original controller tester this remake follows ([PSX-Place](https://www.psx-place.com/threads/ps2-controller-tester-by-jbit.19086/), [ConsoleMods](https://consolemods.org/wiki/PS2:PS2_Controller_Tester)).

## Vibration

Hold **Triangle**, then:

- Move the **left stick down** to set the strong motor (96 levels, **0–95**). Release to center, then push **down again** to turn it off.
- Press **D-pad down** to toggle the weak motor on/off (same press turns it off).

## Exit

Hold **SELECT + START** for about one second (progress bar appears). Works from either port. Returns to the **Free McBoot** browser.

## Build

Requires [ps2dev](https://github.com/ps2dev/ps2dev) (ps2sdk + gsKit). With Podman/Docker:

```bash
cd ps2
podman run --rm -v "$(pwd):/src:Z" -w /src ghcr.io/ps2dev/ps2dev:latest sh -c '
  apk add --no-cache make >/dev/null
  export PS2DEV=/usr/local/ps2dev PS2SDK=/usr/local/ps2dev/ps2sdk
  export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin"
  make
'
```

Produces `controllertester.elf`.

## Run

Copy `controllertester.elf` to USB or Memory Card and launch with uLaunchELF / Free McBoot, or load it in PCSX2.
