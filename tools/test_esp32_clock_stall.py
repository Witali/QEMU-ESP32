#!/usr/bin/env python3
"""Check ESP32 clocks, interrupt status, CCOUNT/CCOMPARE and CPU1 release.

The first machine is CPU-stopped. The second boots only the generated LX6
reset stubs under single-thread TCG. No SDK, flash image or app is needed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import time
import uuid

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve()
TOOLS = HERE.parent
from test_esp32_idf6_compat import StoppedQTest, need

ROM_NAMES = ("esp32-v3-rom.bin", "esp32-v3-rom-app.bin")
APP_CLK, APP_STALL, PERIOD = 0x3ff00030, 0x3ff00034, 0x3ff0003c
RTC_CLK, PLL = 0x3ff48070, 1 << 27
DRAM = 0x3ffb0000
PRO_DONE, APP_DONE = 0x13572468, 0x24681357
TIMER0 = 1 << 6


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stub(app, compare=1024):
    """Encode 24-bit little-endian LX6 instructions from core-esp32 ISA tables."""
    # Both CPUs start at 0x40000400, each with its own IROM. L32R reads
    # literals before that vector relative to the next word boundary.
    code = bytearray(0x400)

    def emit(instruction):
        code.extend(instruction.to_bytes(3, "little"))

    def literal(reg, value):
        slot = reg * 4
        struct.pack_into("<I", code, slot, value)
        offset = (slot - ((len(code) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)

    def store(reg, base, word):
        emit(0x6002 | reg << 4 | base << 8 | word << 16)  # S32I

    def sample(opcode, word):
        emit(opcode | 7 << 4)  # RSR a7, CCOUNT or INTERRUPT
        store(7, 2, word)

    literal(2, DRAM)
    literal(3, APP_DONE if app else PRO_DONE)
    if app:
        store(3, 2, 1)
    else:
        literal(4, RTC_CLK)
        literal(5, PLL)
        literal(6, 0)
        literal(8, compare)
        emit(0x13ea00 | 6 << 4)  # WSR a6, CCOUNT
        emit(0x13f000 | 8 << 4)  # WSR a8, CCOMPARE0
        # With shift=3 an instruction is 8 virtual ns. CPU1 remains
        # gated throughout this measurement. Expect ~328 old-rate ticks.
        code.extend(b"\xf0\x20\x00" * 1024)  # NOP
        sample(0x03e200, 2)
        sample(0x03ea00, 3)
        store(5, 4, 0)  # XTAL 40 MHz -> PLL 160 MHz
        sample(0x03ea00, 4)
        # 768 instructions add ~983 ticks. At the old rate only ~246
        # would have passed, so an unadjusted timer is distinguishable.
        code.extend(b"\xf0\x20\x00" * 768)
        sample(0x03ea00, 5)
        sample(0x03e200, 6)
        store(6, 4, 0)  # PLL -> XTAL while the timer IRQ is pending
        sample(0x03ea00, 7)
        sample(0x03e200, 8)
        emit(0x13f000 | 8 << 4)  # Rewriting CCOMPARE0 acknowledges it
        sample(0x03e200, 9)
        store(3, 2, 0)
    emit(0xffff06)  # J . until the owner stops the VM
    return code


def qmp(stream, command, **arguments):
    request = {"execute": command, "arguments": arguments}
    stream.write(json.dumps(request).encode("ascii") + b"\n")
    stream.flush()
    for _ in range(16):
        reply = json.loads(stream.readline(65536))
        need("error" not in reply, "QMP rejected " + command)
        if "return" in reply:
            return reply["return"]
    raise RuntimeError("QMP event limit")


def clocks(vm, stream, result):
    def check_period(label, mhz):
        expected = (1_000_000_000 << 32) // (mhz * 1_000_000)
        samples = result["periods"][label] = {}
        for name in ("cpu-clk", "cpu0/clk-in", "cpu1/clk-in"):
            samples[name] = qmp(stream, "qom-get", path="/machine/soc/" + name,
                                property="qtest-clock-period")
            need(samples[name] == expected, "Clock " + label + " " + name)

    result["periods"] = {}
    vm.write(RTC_CLK, 0)
    check_period("xtal", 40)
    vm.write(PERIOD, 1)
    vm.write(RTC_CLK, PLL)
    check_period("pll160", 160)
    vm.write(PERIOD, 2)
    check_period("pll240_dport_only", 240)
    vm.write(PERIOD, 3)
    result["selector_after_reserved"] = vm.read(PERIOD)
    need(result["selector_after_reserved"] == 2, "Reserved selector latched")
    check_period("pll240_reserved_ignored", 240)
    vm.write(PERIOD, 0)
    check_period("pll80_dport_only", 80)
    vm.write(RTC_CLK, 0)
    check_period("xtal_again", 40)


def interrupt_status(vm, stream, result):
    def levels():
        return [vm.read(0x3ff000ec + 4 * i) for i in range(6)]

    def drive(source, level):
        vm.command(f"set_irq_in /machine/soc/intmatrix unnamed-gpio-in {source} {level}")

    need(levels() == [0] * 6, "Initial interrupt levels")
    for source in (0, 31, 32, 63, 64, 68):
        drive(source, 1)
    expected = [0x80000001, 0x80000001, 0x11] * 2
    need(levels() == expected, "Interrupt status word boundaries")
    for bank in (0x3ff00104, 0x3ff00218):
        for source in (31, 32):
            vm.write(bank + 4 * source, 2)
    vm.write(0x3ff000ec, 0)
    vm.write(0x3ff00100, 0xffffffff)
    need(levels() == expected, "Remapping or writes changed raw levels")
    drive(31, 0)
    result["interrupt_status"] = levels()
    need(result["interrupt_status"] == [1, 0x80000001, 0x11] * 2,
         "Shared line deassertion")
    qmp(stream, "system_reset")
    for _ in range(100):
        if levels() == [0] * 6:
            break
        time.sleep(.005)
    need(levels() == [0] * 6, "Interrupt levels after reset")
    for bank in (0x3ff00104, 0x3ff00218):
        need(vm.read(bank + 32 * 4) == 6, "Route after reset")


def exercise(vm, stream, result):
    def run_to_marker(word, marker):
        qmp(stream, "cont")
        until = time.monotonic() + 2
        for _ in range(200):
            if vm.read(DRAM + 4 * word) == marker:
                break
            if time.monotonic() >= until:
                break
            time.sleep(.01)
        qmp(stream, "stop")
        need(not qmp(stream, "query-status")["running"], "TCG did not stop")
        result["words"] = [vm.read(DRAM + 4 * i) for i in range(10)]
        need(result["words"][word] == marker, "Missing CPU marker " + str(word))

    need(vm.read(DRAM) == 0 and vm.read(DRAM + 4) == 0, "Dirty mailbox")
    vm.write(APP_CLK, 0)
    vm.write(APP_STALL, 1)
    vm.write(APP_STALL, 0)  # Release must be ineffective with the clock gated.
    vm.write(PERIOD, 1)
    vm.write(RTC_CLK, 0)
    run_to_marker(0, PRO_DONE)
    _, app, early, before, after, late, irq, back, pending, cleared = result["words"]
    need(app == 0, "APP ran while clock gated")
    need(315 <= before <= 345, "40 MHz counter slope")
    need(0 <= after - before <= 12, "CCOUNT jumped on PLL switch")
    need(970 <= late - after <= 1010, "160 MHz counter slope")
    need(0 <= back - late <= 16, "CCOUNT jumped on XTAL switch")
    need(not early & TIMER0 and irq & TIMER0, "CCOMPARE0 not rescheduled")
    need(pending & TIMER0 and not cleared & TIMER0, "Pending timer IRQ")
    # With -S/QMP stop, CPU1 cannot consume HALT before the release.
    vm.write(APP_CLK, 1)
    vm.write(APP_STALL, 1)
    vm.write(APP_STALL, 0)
    run_to_marker(1, APP_DONE)
    need(result["words"][0] == PRO_DONE, "Lost PRO marker")


def run(qemu, rom, folder, phase, result):
    folder.mkdir()
    if phase == "tcg":
        rom = folder
        for i, filename in enumerate(ROM_NAMES):
            (rom / filename).write_bytes(stub(i == 1))
        result["stub_sha256"] = [digest(rom / name) for name in ROM_NAMES]
    accel = (["-accel", "tcg,thread=single", "-icount", "shift=3,sleep=on"]
             if phase == "tcg" else ["-accel", "qtest"])

    def check(vm, stream, result):
        if phase == "tcg":
            exercise(vm, stream, result)
        else:
            clocks(vm, stream, result)
            interrupt_status(vm, stream, result)

    run_machine(qemu, rom, folder, result, accel, check)


def run_machine(qemu, rom, folder, result, accel, check, options=""):
    name = "clock-stall-" + uuid.uuid4().hex
    # QEMU connects to an already bound local socket, with no QMP listener
    # exposed by the emulator. Only the child owned by the helper is stopped.
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        command = [str(qemu), "-L", str(rom), "-name", name,
                   "-machine", "esp32,audiodev=quiet" + options, "-smp", "2", *accel,
                   "-S", "-nic", "none", "-display", "none",
                   "-monitor", "none", "-serial", "none", "-audiodev", "none,id=quiet",
                   "-qtest", "stdio", "-qtest-log", "none",
                   "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        vm = StoppedQTest(command, folder)
        vm.deadline = time.monotonic() + 15
        quit_ok = False
        try:
            vm.read(PERIOD)
            conn, _ = listener.accept()
            with conn, conn.makefile("rwb") as stream:
                conn.settimeout(3)
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                need(not qmp(stream, "query-status")["running"], "Expected -S")
                check(vm, stream, result)
                qmp(stream, "quit")
                quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            vm.close()
            # The generic controller expects to terminate its own running
            # child. An observed successful QMP quit is intentional here.
            errors = [e for e in vm.errors if not (
                quit_ok and e == "QEMU exited before owner cleanup")]
            result.update(exit_code=vm.proc.returncode, qmp_quit=quit_ok,
                          eof=vm.eof.is_set(), controller_errors=len(errors))
        need(quit_ok and not errors and result["eof"],
             f"VM cleanup exit={vm.proc.returncode} errors={errors}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("qemu", "rom-dir", "out"):
        parser.add_argument("--" + arg, type=Path, required=True)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    rom = args.rom_dir.resolve(strict=True)
    out = args.out.resolve()
    # qemu_find_file searches the current directory before -L.
    need(not any(Path(name).exists() for name in ROM_NAMES), "Local ROM shadow")
    out.mkdir(parents=True, exist_ok=False)
    inputs = {"qemu": qemu, "fixture": HERE, "helper": TOOLS / "test_esp32_idf6_compat.py",
              **{name: rom / name for name in ROM_NAMES}}
    report = {"passed": False, "sha256": {k: digest(p) for k, p in inputs.items()}}
    try:
        for phase in ("qtest", "tcg"):
            report[phase] = {}
            run(qemu, rom, out / phase, phase, report[phase])
        report["passed"] = True
    except Exception as exc:
        # Keep diagnostics local and exclude process arguments and paths.
        report["failure"] = type(exc).__name__
        if type(exc) is RuntimeError and len(str(exc)) < 64 and not any(
                c in str(exc) for c in ":\\"):
            report["reason"] = str(exc)
    finally:
        report["unchanged"] = report["sha256"] == {k: digest(p) for k, p in inputs.items()}
        report["passed"] &= report["unchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
