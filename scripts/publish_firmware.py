"""Put the latest esp32-p4-wifi6-r3 build on the install site (docs/, served by GitHub Pages).

Usage (from the project folder):
    python scripts/publish_firmware.py -m "Что нового: ..."          # copy + commit
    python scripts/publish_firmware.py -m "Что нового: ..." --push   # copy + commit + push

Build first: pio run -e esp32-p4-wifi6-r3 (export_p4.py drops the .bin files into firmware/).
NVS (pet saves) is never erased by the site: only bootloader, partition table, otadata and app are written.
"""
import argparse
import datetime
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENV = "esp32-p4-wifi6-r3"
SRC = ROOT / "firmware" / ENV
SITE = ROOT / "docs"
OUT = SITE / "firmware"
BOOT_APP0_CANDIDATES = [
    Path(r"C:\.platformio\packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin"),
    Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin",
]
# Flash layout of the ESP32-P4 (same offsets as the Wokwi merge in export_p4.py).
PARTS = [("bootloader.bin", 0x2000), ("partitions.bin", 0x8000), ("boot_app0.bin", 0xE000), ("firmware.bin", 0x10000)]


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-m", "--notes", default="", help="что нового (покажется на сайте)")
    ap.add_argument("--push", action="store_true", help="сразу отправить на GitHub")
    args = ap.parse_args()

    app = SRC / "firmware.bin"
    if not app.exists():
        sys.exit(f"Нет {app}: сначала собери pio run -e {ENV}")
    boot_app0 = next((p for p in BOOT_APP0_CANDIDATES if p.exists()), None)
    if boot_app0 is None:
        sys.exit("Не нашёл boot_app0.bin в пакетах PlatformIO")

    OUT.mkdir(parents=True, exist_ok=True)
    for name, _ in PARTS:
        shutil.copyfile(boot_app0 if name == "boot_app0.bin" else SRC / name, OUT / name)

    built = datetime.datetime.fromtimestamp(app.stat().st_mtime)
    sha = hashlib.sha256(app.read_bytes()).hexdigest()[:8]
    version = built.strftime("%Y.%m.%d-%H%M")
    bust = f"?v={sha}"  # new URL per build so browsers never flash a cached old file

    manifest = {
        "name": "Тамагочи",
        "version": version,
        "new_install_prompt_erase": False,
        "builds": [{
            "chipFamily": "ESP32-P4",
            "parts": [{"path": f"firmware/{n}{bust}", "offset": off} for n, off in PARTS],
        }],
    }
    (SITE / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")

    release_file = SITE / "release.json"
    history = []
    if release_file.exists():
        history = json.loads(release_file.read_text(encoding="utf-8")).get("history", [])
    entry = {"version": version, "date": built.strftime("%d.%m.%Y %H:%M"), "notes": args.notes.strip(),
             "size": app.stat().st_size, "sha": sha}
    history = [entry] + [h for h in history if h.get("sha") != sha][:9]
    release_file.write_text(json.dumps({"current": entry, "history": history}, ensure_ascii=False, indent=2),
                            encoding="utf-8")
    print(f"Сайт обновлён: версия {version} ({entry['size'] // 1024} КБ)")

    git("add", "docs")
    if not git("diff", "--cached", "--name-only", "--", "docs"):
        print("Изменений нет — коммитить нечего.")
        return
    git("commit", "-m", f"Install site: firmware {version}", "--", "docs")
    print("Закоммичено.")
    if args.push:
        subprocess.run(["git", "push", "origin", "HEAD"], cwd=ROOT, check=True)
        print("Отправлено. GitHub Pages обновится через 1–2 минуты.")
    else:
        print("Чтобы выложить: git push")


if __name__ == "__main__":
    main()
