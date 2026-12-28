"""Export a separately named full-game external-HCI diagnostic project.

Only immutable code/config/licence inputs are selected. Resource payloads are
bound separately; no SDK, compiler, guest, download or physical operation runs.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import subprocess

SOURCE = "46d29306db6e813d2f7faadc73a61279c5829666"
# Exact authorities read by the selected unchanged generators. Existing music
# bytes are copied only for identity checks against the frozen cold pack.
EXTRA_INPUTS = {
    'profiles/powermanga-hybrid/sp63-codec-variants.json',
    'vendor/POWERMANGA_UPSTREAM.json',
    'assets/original-audio/manifest.json',
    'assets/original-audio/music_menu.qoa',
    'assets/original-audio/music_game.qoa',
    'assets/original-audio/music_congratulations.qoa',
    'vendor/powermanga/sounds/music_menu.zik',
    'vendor/powermanga/sounds/music_game.zik',
    'vendor/powermanga/sounds/music_congratulations.zik',
    'assets/original-resources/sd-assets.pmpk',
    'assets/original-resources/sd-assets-compressed.pmpk',
    'assets/original-resources/flash-assets-english.bin',
}
EXTRA_INPUTS.update(
    f'vendor/powermanga/graphics/sprites/stars/star_{family}_{i}.spr'
    for family in ('big', 'little', 'middle', 'spaceship') for i in range(8))
INTERNAL = """    esp_err_t rc=esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();cfg.mode=ESP_BT_MODE_BLE;
    if(rc==ESP_OK)rc=esp_bt_controller_init(&cfg);
    if(rc==ESP_OK)rc=esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if(rc==ESP_OK)rc=esp_nimble_init();
"""
EXTERNAL = """#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC
    /* Named diagnostic: execute the real SDK controller-disabled UART host. */
    esp_err_t rc=nimble_port_init();
#else
""" + INTERNAL + "#endif\n"


class Projection:
    def __init__(self, raw):
        self.original = raw
        self.data = raw
        self.edits = []

    def replace(self, before, after):
        before, after = before.encode(), after.encode()
        if self.data.count(before) != 1:
            raise ValueError("A unique immutable source seam is required")
        self.data = self.data.replace(before, after)
        self.edits.append((before, after))

    def finish(self):
        restored = self.data
        for before, after in reversed(self.edits):
            if restored.count(after) != 1:
                raise ValueError("A unique exact source reversal is required")
            restored = restored.replace(after, before, 1)
        if restored != self.original:
            raise ValueError("Unrelated physical/game/security source changed")
        return self.data


def replacements(originals):
    result = {}
    root = Projection(originals["CMakeLists.txt"])
    root.replace('idf_build_set_property(PM_GAME_BLE_SECURITY "${PM_GAME_BLE_SECURITY}")\n',
        'idf_build_set_property(PM_GAME_BLE_SECURITY "${PM_GAME_BLE_SECURITY}")\n'
        '# Explicit generated diagnostic project, never the physical default.\n'
        'if(NOT PM_APP_PROFILE STREQUAL "powermanga-hybrid" OR\n'
        '   NOT PM_GAME_KEYBOARD STREQUAL "Ble" OR NOT PM_GAME_BLE_BONDS STREQUAL "Persistent" OR\n'
        '   NOT PM_GAME_BLE_SECURITY STREQUAL "Compatible")\n'
        '  message(FATAL_ERROR "Named BLE UART2 diagnostic requires the exact full-game policy/profile")\n'
        'endif()\n'
        'idf_build_set_property(PM_BLE_EXTERNAL_HCI_DIAGNOSTIC 1)\n')
    root.replace('project(powermanga_cyd2usb)', 'project(powermanga_ble_game_uart2_diag)')
    result['CMakeLists.txt'] = root.finish()

    component = Projection(originals['components/pm_bt_keyboard/CMakeLists.txt'])
    component.replace('idf_build_get_property(game_security PM_GAME_BLE_SECURITY)\n',
        'idf_build_get_property(game_security PM_GAME_BLE_SECURITY)\n'
        'idf_build_get_property(pm_ble_diag PM_BLE_EXTERNAL_HCI_DIAGNOSTIC)\n')
    guard = '    if(NOT CONFIG_IDF_TARGET_ESP32 OR CONFIG_PM_QEMU OR CONFIG_BT_BLUEDROID_ENABLED OR\n'
    component.replace(guard,
        '    if(pm_ble_diag)\n'
        '      if(NOT CONFIG_IDF_TARGET_ESP32 OR CONFIG_PM_QEMU OR\n'
        '         CONFIG_BT_CONTROLLER_ENABLED OR NOT CONFIG_BT_CONTROLLER_DISABLED OR\n'
        '         CONFIG_BT_BLUEDROID_ENABLED OR NOT CONFIG_BT_NIMBLE_ENABLED OR\n'
        '         NOT CONFIG_BT_NIMBLE_TRANSPORT_UART OR\n'
        '         NOT CONFIG_BT_NIMBLE_TRANSPORT_UART_PORT EQUAL 2 OR\n'
        '         NOT CONFIG_BT_NIMBLE_HCI_UART_BAUDRATE EQUAL 115200 OR\n'
        '         NOT CONFIG_BT_NIMBLE_HCI_UART_FLOW_CTRL EQUAL 0 OR\n'
        '         NOT CONFIG_BT_NIMBLE_HID_SERVICE OR NOT CONFIG_BT_NIMBLE_SECURITY_ENABLE OR\n'
        '         NOT CONFIG_BT_NIMBLE_SM_SC OR CONFIG_BT_NIMBLE_SM_SC_DEBUG_KEYS)\n'
        '        message(FATAL_ERROR "Exact controller-disabled NimBLE UART2 diagnostic required")\n'
        '      endif()\n'
        '    elseif(NOT CONFIG_IDF_TARGET_ESP32 OR CONFIG_PM_QEMU OR CONFIG_BT_BLUEDROID_ENABLED OR\n')
    end = component.data.decode()
    component.replace(end, end + '\nif(pm_ble_diag AND NOT CMAKE_BUILD_EARLY_EXPANSION)\n'
        '  target_sources(${COMPONENT_LIB} PRIVATE "controller/pm_ble_game_diag.c")\n'
        '  target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_BLE_EXTERNAL_HCI_DIAGNOSTIC=1)\n'
        'endif()\n')
    result['components/pm_bt_keyboard/CMakeLists.txt'] = component.finish()

    controller = Projection(originals['components/pm_bt_keyboard/controller/pm_ble_game.c'])
    controller.replace('#include "esp_bt.h"\n',
        '#ifndef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n#include "esp_bt.h"\n#endif\n')
    controller.replace(INTERNAL, EXTERNAL)
    result['components/pm_bt_keyboard/controller/pm_ble_game.c'] = controller.finish()

    wiring = Projection(originals['profiles/powermanga-hybrid/bluetooth_keyboard.cmake'])
    wiring.replace('get_target_property(pm_bt_units ${COMPONENT_LIB} SOURCES)\n',
        'idf_build_get_property(pm_ble_game_diag PM_BLE_EXTERNAL_HCI_DIAGNOSTIC)\n'
        'get_target_property(pm_bt_units ${COMPONENT_LIB} SOURCES)\n')
    generated = 'set(pm_bt_generated_app "${pm_bt_folder}/app_main_engine.c")\n'
    wiring.replace(generated, generated + 'if(pm_ble_game_diag)\n'
        '  execute_process(COMMAND "${PYTHON}" "${PROJECT_DIR}/tools/prepare_ble_game_diag_app.py"\n'
        '    --input "${pm_bt_generated_app}" --output "${pm_bt_folder}/diag-app_main_engine.c"\n'
        '    COMMAND_ERROR_IS_FATAL ANY)\n'
        '  set(pm_bt_generated_app "${pm_bt_folder}/diag-app_main_engine.c")\n'
        '  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS\n'
        '    "${PROJECT_DIR}/tools/prepare_ble_game_diag_app.py")\n'
        'endif()\n')
    ble_flag = '  target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_GAME_KEYBOARD_BLE=1)\n'
    wiring.replace(ble_flag, ble_flag + '  if(pm_ble_game_diag)\n'
        '    target_sources(${COMPONENT_LIB} PRIVATE "${PROJECT_DIR}/games/powermanga/hybrid/pm_game_ble_diag.c")\n'
        '    target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_BLE_EXTERNAL_HCI_DIAGNOSTIC=1)\n'
        '  endif()\n')
    result['profiles/powermanga-hybrid/bluetooth_keyboard.cmake'] = wiring.finish()

    menu = Projection(originals['games/powermanga/hybrid/pm_game_bluetooth.c'])
    menu.replace('#include "pm_console.h"\n', '#include "pm_console.h"\n'
        '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n#include "pm_ble_game_diag.h"\n'
        '#include "pm_game_ble_diag.h"\n#endif\n')
    scan = '        if(!scanned && current.phase==MB_READY) {submit(ACTION_SCAN,current.token);scanned=true;}\n'
    menu.replace(scan, '        if(!scanned && current.phase==MB_READY) {\n'
        '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
        '            int seeded=pm_ble_game_diag_seed();\n'
        '            pm_console_printf("PMBT DIAG_STORE v=1 result=%d\\n",seeded);\n'
        '            if(seeded) {wipe(&current,sizeof(current));return false;}\n'
        '#endif\n'
        '            submit(ACTION_SCAN,current.token);scanned=true;\n'
        '        }\n')
    status = ('            (unsigned)current.phase,(unsigned)current.error,(unsigned long)current.adapter,'
              '(unsigned)current.pairing,current.peers);\n')
    menu.replace(status, status + '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
        '        pm_game_ble_diag_query();\n#endif\n')
    result['games/powermanga/hybrid/pm_game_bluetooth.c'] = menu.finish()
    return result


def selected_file(path):
    parts = Path(path).parts
    if '.private' in path or any(p in ['docs','build','.cache','.git','perf','benchmarks'] for p in parts):
        return False
    if path in ['CMakeLists.txt','COPYING','sdkconfig.defaults','.idf-version'] or path in EXTRA_INPUTS:
        return True
    prefixes = ('apps/','boards/','components/','configs/','games/','main/','profiles/',
                'tools/','vendor/','tests/','research/music-samples/firmware/')
    if not path.startswith(prefixes):
        return False
    return (Path(path).suffix.lower() in ['.c','.h','.s','.cpp','.cc','.hpp','.inc','.cmake',
            '.py','.ps1','.psm1','.csv','.in','.defaults','.ld','.lf','.lds'] or
            Path(path).name in ['CMakeLists.txt','Kconfig','Kconfig.in','Kconfig.projbuild',
                               'sdkconfig.defaults','idf_component.yml','COPYING','LICENSE','LICENSE.txt'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--firmware',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    task = here.parents[2]
    output = args.output.resolve()
    if output.exists() or not output.is_relative_to((task/'.build').resolve()):
        raise ValueError('Fresh ignored task-owned output required')
    review = json.loads((task/'docs/validation/ble-game-source-preparation-20261228.json').read_text())
    if review['sourceCommit'] != SOURCE:
        raise ValueError('Exact reviewed firmware source required')
    files = subprocess.check_output(['git','ls-tree','-r','--name-only',SOURCE],cwd=args.firmware).decode().splitlines()
    if not EXTRA_INPUTS.issubset(files):
        raise ValueError('Exact selected generator authorities required')
    names = [name for name in files if selected_file(name)]
    originals = {}
    pins = {}
    output.mkdir(parents=True)
    with subprocess.Popen(['git','cat-file','--batch'],cwd=args.firmware,stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE,stderr=subprocess.DEVNULL) as reader:
        for name in names:
            reader.stdin.write((SOURCE+':'+name+'\n').encode());reader.stdin.flush()
            fields = reader.stdout.readline().split()
            if len(fields)!=3 or fields[1]!=b'blob':
                raise ValueError('Selected regular source blob required')
            size=int(fields[2]);data=reader.stdout.read(size)
            if len(data)!=size or reader.stdout.read(1)!=b'\n':
                raise ValueError('Complete immutable source blob required')
            if name in review['sourcePins'] and sha256(data).hexdigest()!=review['sourcePins'][name]:
                raise ValueError('Reviewed source input drifted')
            pins[name]=sha256(data).hexdigest()
            target=output/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
            if name in ['CMakeLists.txt','components/pm_bt_keyboard/CMakeLists.txt',
                'components/pm_bt_keyboard/controller/pm_ble_game.c',
                'profiles/powermanga-hybrid/bluetooth_keyboard.cmake',
                'games/powermanga/hybrid/pm_game_bluetooth.c','configs/input/ble-compatible.defaults']:
                originals[name]=data
        reader.stdin.close()
        if reader.wait(timeout=10)!=0:
            raise ValueError('Immutable source reader failed')
    edits=replacements(originals)
    config=originals['configs/input/ble-compatible.defaults']
    config_extra=(here/'templates/external-hci.defaults').read_bytes()
    edits['configs/input/ble-compatible.defaults']=config+b'\n'+config_extra
    if edits['configs/input/ble-compatible.defaults'].removesuffix(b'\n'+config_extra)!=config:
        raise ValueError('Exact diagnostic configuration reversal required')
    added = {
        'components/pm_bt_keyboard/controller/pm_ble_game_diag.c':'pm_ble_game_diag.c',
        'components/pm_bt_keyboard/include/pm_ble_game_diag.h':'pm_ble_game_diag.h',
        'games/powermanga/hybrid/pm_game_ble_diag.c':'pm_game_ble_diag.c',
        'games/powermanga/hybrid/pm_game_ble_diag.h':'pm_game_ble_diag.h'}
    for name, data in edits.items():
        (output/name).write_bytes(data)
    for name, template in added.items():
        data=(here/'templates'/template).read_bytes()
        target=output/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
    app_tool=output/'tools/prepare_ble_game_diag_app.py'
    app_tool.write_bytes((here/'prepare_app.py').read_bytes())
    receipt=dict(scope='source-only full-game external-HCI diagnostic projection',
        sourceCommit=SOURCE,project='powermanga_ble_game_uart2_diag',
        originalPins=pins,selectedSourceFiles=len(pins),historicalDocumentsExported=False,
        privateDescriptorExported=False,resourcePayloadsReencoded=False,
        changes={name:dict(originalSHA256=pins[name],generatedSHA256=sha256(data).hexdigest(),
                          exactReversal=True) for name,data in edits.items()},
        addedFiles={name:sha256((output/name).read_bytes()).hexdigest() for name in added},
        appProjectorSHA256=sha256(app_tool.read_bytes()).hexdigest(),
        CONFIG_PM_QEMU=False,realControllerDisabledHost=True,physicalSourceModified=False,
        sdkModified=False,compiled=False,guestStarted=False)
    (output/'DIAGNOSTIC_SOURCE.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print(json.dumps(dict(sourceCommit=SOURCE,selectedSourceFiles=len(pins),
        projectedFiles=len(edits),addedSourceFiles=len(added)+1,
        sourceMapSHA256=sha256((output/'DIAGNOSTIC_SOURCE.json').read_bytes()).hexdigest(),
        compiled=False,guestStarted=False)))


if __name__=='__main__':
    main()
