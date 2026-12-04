from pathlib import Path
from shutil import copyfile
Import("env")

# The platform's generic elf2image invocation omits the SDK revision limits.
# Encode them explicitly in BOTH bootloader and application headers.
revision_min, revision_max = ((301, 399) if env.BoardConfig().get("build.chip_variant") == "esp32p4" else (1, 199))
revision_flags = ["--min-rev-full", str(revision_min), "--max-rev-full", str(revision_max)]
env.Append(ELF2BINFLAGS=revision_flags)
env.AddPostAction(
    "$BUILD_DIR/bootloader.bin",
    env.VerboseAction(
        '$OBJCOPY --chip esp32p4 elf2image ' + ' '.join(revision_flags)
        + ' --flash-mode ${__get_board_flash_mode(__env__)} --flash-freq ${__get_board_f_image(__env__)}'
        + ' --flash-size 32MB -o "$TARGET" "$SOURCE"',
        "Setting P4 bootloader revision limits",
    ),
)

def export_p4(source, target, env):
    build = Path(env.subst("$BUILD_DIR"))
    dest = Path(env.subst("$PROJECT_DIR")) / "firmware" / env.subst("$PIOENV")
    dest.mkdir(parents=True, exist_ok=True)
    for name in ("bootloader.bin", "partitions.bin", "firmware.elf", "firmware.bin"):
        staged = dest / (name + ".tmp")
        copyfile(build / name, staged)
        staged.replace(dest / name)
    if env.subst("$PIOENV") == "esp32-p4-wokwi":
        merge_for_wokwi(dest, env)

def merge_for_wokwi(dest, env):
    # Wokwi boots a whole flash image: bootloader at 0x2000 on the P4.
    platform = env.PioPlatform()
    esptool = Path(platform.get_package_dir("tool-esptoolpy")) / "esptool.py"
    app0 = Path(platform.get_package_dir("framework-arduinoespressif32")) / "tools" / "partitions" / "boot_app0.bin"
    out = Path(env.subst("$PROJECT_DIR")) / "sim-p4" / "firmware_merged.bin"
    env.Execute(env.VerboseAction(
        '"$PYTHONEXE" "%s" --chip esp32p4 merge_bin -o "%s" --flash_mode keep --flash_freq keep --flash_size keep '
        '0x2000 "%s" 0x8000 "%s" 0xe000 "%s" 0x10000 "%s"' % (
            esptool, out, dest / "bootloader.bin", dest / "partitions.bin", app0, dest / "firmware.bin"),
        "Merging Wokwi flash image"))

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", export_p4)
