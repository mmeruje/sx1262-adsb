#!/usr/bin/env python3
"""Collect the Cardputer ADV standalone ZIP and Launcher app binary."""
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-cardputer"
OUT = ROOT / "firmware"

def package():
    layout = json.loads((BUILD / "flasher_args.json").read_text())["flash_files"]
    names = {0: "bootloader.bin", 0x8000: "partitions.bin", 0x10000: "receiver.bin"}
    if {int(k, 0) for k in layout} != set(names):
        raise ValueError("ESP-IDF flash layout changed; check the installer")
    files = {names[int(k, 0)]: BUILD / path for k, path in layout.items()}
    files["install.py"] = ROOT / "install/cardputer.py"
    files["README.txt"] = ROOT / "install/Cardputer-ADV.txt"
    files["NOTICES.txt"] = OUT / "NOTICES.txt"
    OUT.mkdir(exist_ok=True)
    bundle = OUT / "cardputer-adv-adsb.zip"
    with ZipFile(bundle, "w") as zipfile:
        for name, path in sorted(files.items()):
            entry = ZipInfo(name)
            entry.compress_type = ZIP_DEFLATED
            entry.external_attr = 0o100644 << 16
            zipfile.writestr(entry, path.read_bytes())
    app = OUT / "cardputer-adv-adsb.bin"
    app.write_bytes(files["receiver.bin"].read_bytes())
    with (OUT / "SHA256SUMS").open("w") as checks:
        for path in sorted(OUT.glob("*.zip")) + sorted(OUT.glob("*.bin")) + sorted(OUT.glob("*.uf2")):
            print(hashlib.sha256(path.read_bytes()).hexdigest(), " " + path.name, file=checks)

if __name__ == "__main__":
    package()
