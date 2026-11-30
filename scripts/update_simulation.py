from pathlib import Path
from shutil import copyfile

Import("env")


def update_simulation(source, target, env):
    build = Path(target[0].get_abspath()).parent
    destination = Path(env.subst("$PROJECT_DIR")) / "simulation"
    destination.mkdir(exist_ok=True)
    # Replace the watched binary last, when the other artifacts are ready.
    for name in ("bootloader.bin", "partitions.bin", "firmware.elf", "firmware.bin"):
        staged = destination / (name + ".tmp")
        copyfile(build / name, staged)
        staged.replace(destination / name)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", update_simulation)
