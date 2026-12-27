#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Export a disposable, source-bound adaptation; never edit the SDK in place."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil

PINNED = {
    'main/esp_hid_host_main.c': 'a9ffc7744b24343e178ccb1734bf88e0f36e5ca14d22c09302ae08b3942a7835',
    'main/esp_hid_gap.c': 'c97db33a630be5e7c5f65fefcd33abcf51269353a66b97f4dcadb12032d14ce7',
    'main/esp_hid_gap.h': 'a032c74789b51d0b2254c7f666f56de364e9c2cea63adf6dcbb04f28f3f591ca',
    'main/Kconfig.projbuild': 'd52db5501165dde125fe32dda64f212f52eda85d87731c2668e60ed56e306da5',
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('SDK adaptation anchor is absent or ambiguous')
    return text.replace(old, new)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    sdk = args.sdk.resolve()
    example = sdk / 'examples/bluetooth/esp_hid_host'
    output = args.output.resolve()
    if output.exists() or sdk == output or sdk in output.parents:
        raise ValueError('Fresh output outside the SDK is required')
    for name, expected in PINNED.items():
        if sha(example / name) != expected:
            raise ValueError('Pinned SDK example changed: ' + name)
    gap = (example / 'main/esp_hid_gap.c').read_text(encoding='utf-8')
    gap = replace_once(gap, '#define GAP_DBG_PRINTF(...) printf(__VA_ARGS__)',
                       '#define GAP_DBG_PRINTF(...) do { } while (0)')
    gap = replace_once(gap, '#include "esp_hid_gap.h"',
                       '#include "esp_hid_gap.h"\n#include "uart2_hci.h"\n'
                       'void hidtest_confirm_request(const uint8_t *, uint32_t);\n'
                       'void hidtest_association_failed(void);')
    begin = gap.index('    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();')
    end = gap.index('    esp_bluedroid_config_t bluedroid_cfg', begin)
    # Real external-driver registration; real init/enable remains below.
    gap = gap[:begin] + '''    if (mode != ESP_BT_MODE_CLASSIC_BT) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    ret = test_uart2_start();
    if (ret != ESP_OK) { return ret; }
    ret = esp_bluedroid_attach_hci_driver(test_uart2_driver());
    if (ret != ESP_OK) {
        test_uart2_stop();
        return ret;
    }

''' + gap[end:]
    begin = gap.index('    case ESP_BT_GAP_CFM_REQ_EVT: {')
    end = gap.index('    case ESP_BT_GAP_KEY_REQ_EVT:', begin)
    gap = gap[:begin] + '''    case ESP_BT_GAP_CFM_REQ_EVT:
        hidtest_confirm_request(param->cfm_req.bda, param->cfm_req.num_val);
        break;
''' + gap[end:]
    gap = replace_once(gap, '    case ESP_BT_GAP_MODE_CHG_EVT:',
                       '    case ESP_BT_GAP_AUTH_CMPL_EVT:\n'
                       '        if (param->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS) {\n'
                       '            hidtest_association_failed();\n'
                       '        }\n        break;\n'
                       '    case ESP_BT_GAP_MODE_CHG_EVT:')
    begin = gap.index('    case ESP_BT_GAP_PIN_REQ_EVT: {')
    end = gap.index('    default:', begin)
    gap = gap[:begin] + '''    case ESP_BT_GAP_PIN_REQ_EVT: {
        esp_bt_pin_code_t unused_pin = {0};
        esp_bt_gap_pin_reply(param->pin_req.bda, false, 0, unused_pin);
        break;
    }
''' + gap[end:]
    gap = replace_once(gap, '    esp_bt_pin_code_t pin_code;\n'
                       '    esp_bt_gap_set_pin(pin_type, 0, pin_code);',
                       '    esp_bt_pin_code_t pin_code = {0};\n'
                       '    esp_bt_gap_set_pin(pin_type, 0, pin_code);')
    # Numeric-challenge logging is suppressed at run time and build time;
    # GAP raw printf is disabled above. No HCI snoop logging is enabled.
    output.mkdir(parents=True)
    (output / 'main').mkdir()
    for name in ['CMakeLists.txt', 'partitions.csv', 'sdkconfig.defaults']:
        shutil.copyfile(here / name, output / name)
    for path in (here / 'main').iterdir():
        if path.is_file():
            shutil.copyfile(path, output / 'main' / path.name)
    for name in ['esp_hid_gap.h', 'Kconfig.projbuild']:
        shutil.copyfile(example / 'main' / name, output / 'main' / name)
    (output / 'main/esp_hid_gap.c').write_text(gap, encoding='utf-8', newline='\n')
    (output / 'upstream').mkdir()
    # Preserve originals and their embedded license notices for exact review.
    for name in PINNED:
        target = output / 'upstream' / Path(name).name
        shutil.copyfile(example / name, target)
    result = dict(kind='adapted-official-example-source-only', upstream=PINNED,
                  files={p.relative_to(output).as_posix(): sha(p)
                         for p in sorted(output.rglob('*')) if p.is_file()},
                  changes=['controller-disabled external UART2 startup',
                           'aggregate receipt callback and exact synthetic selection',
                           'UART0 explicit association approve/reject command',
                           'reject legacy PIN; suppress raw example logs'])
    (output / 'source-map.json').write_text(json.dumps(result, indent=2) + '\n',
                                          encoding='utf-8')
    print(json.dumps(dict(files=len(result['files']), sourceMapSHA256=sha(output / 'source-map.json'))))


if __name__ == '__main__':
    main()
