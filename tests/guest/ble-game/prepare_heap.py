"""Create a fresh named Compact16 heap-observation source export; never build."""
from pathlib import Path
from hashlib import sha256
import argparse
import json

from prepare import Projection
from prepare_shots import export


def prepare(firmware, output):
    here = Path(__file__).resolve().parent
    base = export(firmware, output, "Compact16")
    output = output.resolve()
    root_path = output / "CMakeLists.txt"
    root = Projection(root_path.read_bytes())
    root.replace("project(powermanga_ble_game_uart2_diag)",
                 "project(powermanga_ble_game_heap_uart2_diag)")
    root_path.write_bytes(root.finish())

    profile_path = output / "profiles/powermanga-hybrid/profile.cmake"
    profile_original = profile_path.read_bytes()
    profile = Projection(profile_original)
    before = '''  foreach(module IN LISTS engine_modules)
    target_sources(${COMPONENT_LIB} PRIVATE "${engine_dir}/${module}.c")
    set_source_files_properties("${engine_dir}/${module}.c" PROPERTIES COMPILE_OPTIONS "-Wno-error;-Wno-format")
  endforeach()
'''
    after = '''  set(pm_heap_tools "${CMAKE_BINARY_DIR}/heap-observation/tools.c")
  execute_process(COMMAND "${PYTHON}" "${PROJECT_DIR}/tools/prepare_heap_tools.py"
      --input "${engine_dir}/tools.c" --output "${pm_heap_tools}"
      COMMAND_ERROR_IS_FATAL ANY)
  foreach(module IN LISTS engine_modules)
    set(pm_engine_operand "${engine_dir}/${module}.c")
    if(module STREQUAL "tools")
      set(pm_engine_operand "${pm_heap_tools}")
    endif()
    target_sources(${COMPONENT_LIB} PRIVATE "${pm_engine_operand}")
    set_source_files_properties("${pm_engine_operand}" PROPERTIES COMPILE_OPTIONS "-Wno-error;-Wno-format")
  endforeach()
  target_sources(${COMPONENT_LIB} PRIVATE
      "${PROJECT_DIR}/games/powermanga/hybrid/pm_game_heap_failure.c"
      "${PROJECT_DIR}/games/powermanga/hybrid/pm_heap_post_failure.c")
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_GAME_HEAP_OBSERVATION=1)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
      "${PROJECT_DIR}/tools/prepare_heap_tools.py")
'''
    profile.replace(before, after)
    profile_path.write_bytes(profile.finish())
    additions = {
        "tools/prepare_heap_tools.py": here / "prepare_heap_tools.py",
        "games/powermanga/hybrid/pm_game_heap_failure.c": here / "templates/pm_game_heap_failure.c",
        "games/powermanga/hybrid/pm_game_heap_failure.h": here / "templates/pm_game_heap_failure.h",
        "games/powermanga/hybrid/pm_heap_post_failure.c": here / "reference/pm_heap_post_failure.c",
        "games/powermanga/hybrid/pm_heap_post_failure.h": here / "reference/pm_heap_post_failure.h",
    }
    for name, source in additions.items():
        destination = output / name
        if destination.exists():
            raise ValueError("Fresh diagnostic addition required")
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(source.read_bytes())
    record_path = output / "DIAGNOSTIC_SOURCE.json"
    record = json.loads(record_path.read_bytes())
    record["heapObservation"] = dict(
        name="powermanga_ble_game_heap_uart2_diag",
        scope="Post-return numeric failed-malloc observation only",
        baseSourceMapSHA256=base["sourceMapSHA256"],
        addedFiles={name: sha256(source.read_bytes()).hexdigest()
                    for name, source in additions.items()},
        profilePreimageSHA256=sha256(profile_original).hexdigest(),
        profileProjectedSHA256=sha256(profile_path.read_bytes()).hexdigest(),
        rootProjectedSHA256=sha256(root_path.read_bytes()).hexdigest(),
        exactReversal=True, originalGeneratedToolsUnchanged=True,
        genuineMallocPreserved=True, callbacksRegistered=False,
        capabilities=6144, snapshotTiming="after return, racing and non-atomic",
        compiled=False, guestStarted=False, repairAccepted=False)
    record_path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8", newline="\n")
    return dict(sourceMapSHA256=sha256(record_path.read_bytes()).hexdigest(),
                compiled=False, guestStarted=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(prepare(args.firmware, args.output)))
