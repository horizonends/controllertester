#!/usr/bin/env python3
"""Launch the tester on Linux with a temporary PCSX2 keyboard and video setup."""

import configparser
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def preview():
    version = (ROOT / "VERSION").read_text().strip()
    elf = ROOT / "ps2" / f"controllertester-{version}.elf"
    emulator = shutil.which("pcsx2") or shutil.which("pcsx2-qt")
    if not emulator:
        raise SystemExit("Add pcsx2 or pcsx2-qt to PATH first.")
    if not elf.is_file():
        raise SystemExit(f"Build the live tester first. Missing {elf}")

    # Read the selected BIOS location and input bindings only. A separate
    # config directory keeps generated NVM files, cards and settings isolated.
    home = Path(os.getenv("XDG_CONFIG_HOME", Path.home() / ".config")) / "PCSX2"
    source = configparser.ConfigParser(interpolation=None, strict=False)
    source.optionxform = str
    source.read(home / "inis" / "PCSX2.ini")
    bios = home / source.get("Folders", "Bios", fallback="bios")
    bios /= source.get("Filenames", "BIOS", fallback="")
    if not bios.is_file():
        raise SystemExit("Select a BIOS in PCSX2 before launching the tester.")

    config = configparser.ConfigParser(interpolation=None)
    config.optionxform = str
    config["UI"] = {"SettingsVersion": source.get("UI", "SettingsVersion", fallback="1"),
                    "SetupWizardIncomplete": "false", "ConfirmShutdown": "false",
                    "PauseOnFocusLoss": "false", "RenderToSeparateWindow": "true",
                    "HideMainWindowWhenRunning": "true"}
    config["Filenames"] = {"BIOS": bios.name}
    # Native software rendering, sharp presentation and no audio device.
    config["EmuCore/GS"] = {"AspectRatio": "16:9", "linear_present_mode": "2",
                            "Renderer": "13"}
    config["SPU2/Output"] = {"Backend": "Null"}
    config["MemoryCards"] = {"Slot1_Enable": "false", "Slot2_Enable": "false"}
    for section in ("InputSources", "Hotkeys", "Pad1", "Pad2"):
        if section in source:
            config[section] = source[section]
    if "Pad1" not in config:
        config["Pad1"] = {}
    config["Pad1"].update({"Type": "DualShock2", "Analog": "Keyboard/B",
                           "Pressure": "Keyboard/V", "PressureModifier": "0.5"})

    with tempfile.TemporaryDirectory(prefix="controller-tester-") as folder:
        base = Path(folder) / "PCSX2"
        (base / "bios").mkdir(parents=True)
        (base / "bios" / bios.name).symlink_to(bios.resolve())
        (base / "inis").mkdir()
        with (base / "inis" / "PCSX2.ini").open("w") as out:
            config.write(out)
        return subprocess.call([emulator, "-batch", "-nofullscreen", "-elf", str(elf)],
                               env={**os.environ, "XDG_CONFIG_HOME": folder})


if __name__ == "__main__":
    raise SystemExit(preview())
