"""Export the immutable real firmware and SDK port into a fresh guest tree.

Preparation only: no compiler, downloads, SDK mutation, NVS erase or VM launch.
The physical component's CMake guards and controller path stay untouched.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import shutil
import subprocess

FIRMWARE = "fdf1de5e394df60f8323868c817f115116d3748c"
SDK_HID = "4e6502bf1f6f5cd1fc7a745d35dd4c315b0ad9dae4da320a2592e6155cf47d52"
INTERNAL = """    esp_err_t rc=esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();cfg.mode=ESP_BT_MODE_BLE;
    if(rc==ESP_OK)rc=esp_bt_controller_init(&cfg);
    if(rc==ESP_OK)rc=esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if(rc==ESP_OK)rc=esp_nimble_init();
"""
EXTERNAL = """    /* Explicit diagnostic external HCI; genuine SDK host initialization. */
    esp_err_t rc=nimble_port_init();
"""
INTERNAL_HEADER = b'#include "esp_bt.h"\n'
EXTERNAL_HEADER = b'/* External-HCI guest does not include the internal-controller API. */\n'


def digest(data):
    return sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--policy", choices=["Strict", "Compatible"], default="Strict")
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    output = args.output.resolve()
    if output.exists():
        raise ValueError("Fresh task-owned output directory required")

    def exported(name):
        return subprocess.check_output(
            ["git", "show", FIRMWARE + ":" + name], cwd=args.firmware)

    # Resolve and verify source before creating any output.
    resolved = subprocess.check_output(
        ["git", "rev-parse", FIRMWARE + "^{commit}"], cwd=args.firmware
    ).decode().strip()
    if resolved != FIRMWARE:
        raise ValueError("Exact immutable firmware commit required")
    sdk_hid = (args.sdk / "components/esp_hid/src/nimble_hidh.c").read_bytes()
    if digest(sdk_hid) != SDK_HID:
        raise ValueError("Pinned real SDK HID port required")
    firmware_files = {}
    for name in ["keyboard_report", "keyboard_latch", "keyboard_glyph", "keyboard_scan"]:
        path = "components/pm_bt_keyboard/protocol/" + name + ".c"
        firmware_files[path] = exported(path)
    for name in ["keyboard_report", "keyboard_latch", "keyboard_glyph", "keyboard_scan",
                 "keyboard_security", "mini_boot", "pm_ble_game", "pm_mini_transport"]:
        path = "components/pm_bt_keyboard/include/" + name + ".h"
        firmware_files[path] = exported(path)
    controller_path = "components/pm_bt_keyboard/controller/pm_ble_game.c"
    controller = exported(controller_path)
    if controller.count(INTERNAL.encode()) != 1 or controller.count(INTERNAL_HEADER) != 1:
        raise ValueError("Unique internal-controller startup seam required")
    external = controller.replace(INTERNAL.encode(), EXTERNAL.encode())
    external = external.replace(INTERNAL_HEADER, EXTERNAL_HEADER)
    restored = external.replace(EXTERNAL_HEADER, INTERNAL_HEADER)
    if restored.replace(EXTERNAL.encode(), INTERNAL.encode()) != controller:
        raise ValueError("All non-startup firmware bytes must reverse exactly")
    firmware_files[controller_path] = controller
    policy = exported("tools/prepare_ble_hid.py")
    lifecycle = exported("tools/ble_hid_lifecycle.c")
    firmware_license = exported("COPYING")
    sdk_license = (args.sdk / "LICENSE").read_bytes()

    output.mkdir(parents=True)
    policy_path = output / "immutable_prepare_ble_hid.py"
    policy_path.write_bytes(policy)
    (output / "ble_hid_lifecycle.c").write_bytes(lifecycle)
    namespace = {"__name__": "immutable_firmware_policy", "__file__": str(policy_path)}
    exec(compile(policy, str(policy_path), "exec"), namespace)
    port = namespace["overlay"](sdk_hid)
    # Own project templates only; actual firmware/SDK copies remain ignored output.
    for relative in ["CMakeLists.txt", "sdkconfig.defaults", "partitions.csv", "main/CMakeLists.txt", "main/Kconfig.projbuild",
                     "main/main.c", "components/fixture_input/CMakeLists.txt"]:
        target = output / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / relative, target)
    if args.policy == "Compatible":
        defaults = (output / "sdkconfig.defaults").read_bytes()
        original = defaults
        edits = [("CONFIG_BT_NIMBLE_SM_SC_ONLY=1", "CONFIG_BT_NIMBLE_SM_SC_ONLY=0"),
                 ("# CONFIG_BT_NIMBLE_SM_LEGACY is not set", "CONFIG_BT_NIMBLE_SM_LEGACY=y"),
                 ("# CONFIG_PM_BLE_FIXTURE_COMPATIBLE is not set", "CONFIG_PM_BLE_FIXTURE_COMPATIBLE=y")]
        for before, after in edits:
            before, after = before.encode(), after.encode()
            if defaults.count(before) != 1:
                raise ValueError("Unique named diagnostic policy setting required")
            defaults = defaults.replace(before, after)
        restored = defaults
        for before, after in reversed(edits):
            restored = restored.replace(after.encode(), before.encode())
        if restored != original or b"CONFIG_BT_NIMBLE_SM_LVL=" in defaults:
            raise ValueError("Only explicit named policy configuration may change")
        ending = b"\r\n" if defaults.endswith(b"\r\n") else b"\n"
        (output / "sdkconfig.defaults").write_bytes(defaults + b"CONFIG_BT_NIMBLE_SM_LVL=2" + ending)
    copied = {}
    prefix = "components/pm_bt_keyboard/"
    for name, data in firmware_files.items():
        target = output / "components/fixture_input" / name.removeprefix(prefix)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(external if name == controller_path else data)
        copied[name] = {"originalSHA256": digest(data),
                        "generatedSHA256": digest(target.read_bytes())}
    sdk_files = {}
    sdk_component = args.sdk / "components/esp_hid"
    for original in sorted(sdk_component.rglob("*")):
        if not original.is_file():
            continue
        relative = original.relative_to(sdk_component)
        target = output / "components/esp_hid" / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        data = original.read_bytes()
        target.write_bytes(port if relative.as_posix() == "src/nimble_hidh.c" else data)
        sdk_files[relative.as_posix()] = {"originalSHA256": digest(data),
                                        "generatedSHA256": digest(target.read_bytes())}
    (output / "firmware-COPYING").write_bytes(firmware_license)
    (output / "sdk-LICENSE").write_bytes(sdk_license)
    manifest = {"firmwareCommit": FIRMWARE, "firmwareFiles": copied,
                "policyGeneratorSHA256": digest(policy),
                "lifecycleSHA256": digest(lifecycle), "securityPolicy": args.policy,
                "policyConfigTemplateSHA256": digest((source / "sdkconfig.defaults").read_bytes()),
                "policyConfigGeneratedSHA256": digest((output / "sdkconfig.defaults").read_bytes()),
                "sdkHidFiles": sdk_files,
                "startupOnlyOverlay": True, "controllerHeaderExcluded": True,
                "physicalSourceModified": False,
                "sdkModified": False, "compiled": False}
    (output / "source-map.json").write_text(json.dumps(manifest, indent=2) + "\n",
                                            encoding="utf-8")
    print(json.dumps({"firmwareCommit": FIRMWARE, "firmwareFiles": len(copied),
                      "sdkHidFiles": len(sdk_files), "securityPolicy": args.policy, "compiled": False}))


if __name__ == "__main__":
    main()
