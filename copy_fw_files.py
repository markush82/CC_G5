Import("env")
import os
import shutil
import subprocess
import tempfile
import zipfile
from pathlib import Path

# Get the version number from the build environment.
firmware_version = os.environ.get('VERSION', "")
if firmware_version == "":
    firmware_version = "0.0.1"
firmware_version = firmware_version.lstrip("v")
firmware_version = firmware_version.strip(".")

# Get the ZIP filename from the build environment.
community_project = env.GetProjectOption('custom_community_project', "")

# Get the custom folder from the build environment.
custom_source_folder = env.GetProjectOption('custom_source_folder', "")

# Get the foldername inside the zip file from the build environment.
community_folder = env.GetProjectOption('custom_community_folder', "")

platform = env.BoardConfig().get("platform", {})

def copy_fw_files(source, target, env):
    firmware = Path(str(target[0]))
    community = Path(custom_source_folder) / "Community"
    staging = Path("_build") / community

    if platform == "raspberrypi":
        firmware = firmware.with_suffix(".uf2")
    elif platform == "espressif32":
        merged = merge_bin(env)
        version = firmware_version.replace(".", "_")
        board_name = env["PIOENV"]
        firmware = firmware.with_name(f"{board_name}_merged_{version}.bin")
        merged.replace(firmware)

    shutil.copytree(community, staging, dirs_exist_ok=True)
    (staging / "firmware").mkdir(parents=True, exist_ok=True)
    shutil.copy(firmware, staging / "firmware")

    dist = Path("_dist")
    dist.mkdir(exist_ok=True)
    archive = dist / f"{community_project}_{firmware_version}.zip"
    create_zip(community, firmware, archive)


def create_zip(community, firmware, archive):
    with tempfile.NamedTemporaryFile(dir=archive.parent, delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        with zipfile.ZipFile(temporary_path, "w") as package:
            for path in sorted(community.rglob("*")):
                if path.is_file():
                    package.write(path, Path(community_folder) / path.relative_to(community))
            package.write(firmware, Path(community_folder) / "firmware" / firmware.name)
        temporary_path.replace(archive)
    finally:
        temporary_path.unlink(missing_ok=True)


def merge_bin(env):
    board = env.BoardConfig()
    app_bin = "$BUILD_DIR/${PROGNAME}.bin"
    merged_bin = Path(env.subst("$BUILD_DIR/${PROGNAME}_merged.bin"))
    flash_images = env.Flatten(env.get("FLASH_EXTRA_IMAGES", [])) + ["$ESP32_APP_OFFSET", app_bin]
    esptool = Path(env.subst("$OBJCOPY"))
    if esptool.suffix.lower() == ".py":
        executable = [env.subst("$PYTHONEXE"), str(esptool)]
        merge_options = ["merge_bin", "--fill-flash-size"]
    else:
        if os.name == "nt" and not esptool.suffix:
            esptool = esptool.with_suffix(".exe")
        executable = [str(esptool)]
        merge_options = ["merge-bin", "--pad-to-size"]

    subprocess.run(
        executable
        + ["--chip", board.get("build.mcu", "esp32")]
        + merge_options
        + [board.get("upload.flash_size", "4MB"), "-o", str(merged_bin)]
        + [env.subst(str(image)) for image in flash_images],
        check=True,
    )
    return merged_bin


env.AddPostAction("$BUILD_DIR/${PROGNAME}.hex", copy_fw_files)
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy_fw_files)