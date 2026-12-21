#!/usr/bin/env python3
"""Exercise classic ESP32 UART0 over TCP with a QTest-controlled virtual clock."""
import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import socket
import sys
import time
import uuid
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_clock_stall import ROM_NAMES, digest, qmp
from test_esp32_idf6_compat import StoppedQTest, need

UART = 0x3ff40000
FIFO, RAW, ST, ENA, CLR = (UART + n for n in (0, 4, 8, 12, 16))
CLKDIV, STATUS, CONF1, MEM_RX = (UART + n for n in (0x14, 0x1c, 0x24, 0x60))
FULL, OVERFLOW, TIMEOUT = 1, 1 << 4, 1 << 8
CAPACITY = 128
NS = 1_000_000_000


def wait_for(read, expected):
    # Socket dispatch is asynchronous. Never advance virtual time to poll it.
    until = time.monotonic() + 2
    while (observed := read()) != expected:
        need(time.monotonic() < until, f"Expected {expected}, got {observed}")
        time.sleep(.001)


def exercise(vm, serial, fast, divider, fraction):
    baud = (40_000_000 << 4) // ((divider << 4) + fraction)
    hold = CAPACITY * 10 * NS // baud
    idle = 2 * 8 * NS // baud
    deadline = idle if fast else hold + 10_000_000

    def step(ns):
        return int(vm.command(f"clock_step {ns}"), 0)

    def count():
        return vm.read(STATUS) & 255

    def drain(n):
        return bytes(vm.read(FIFO) for _ in range(n))

    def irq(raw, enabled=FULL | TIMEOUT):
        need(vm.read(RAW) & (FULL | OVERFLOW | TIMEOUT) == raw, "RX raw IRQ")
        need(vm.read(ST) == (raw & enabled), "RX masked IRQ")
        # UART0 is interrupt source 34 in both DPORT status banks.
        for address in (0x3ff000f0, 0x3ff000fc):
            need(bool(vm.read(address) & 4) == bool(raw & enabled), "UART0 IRQ line")

    need(count() == 0, "Initial RX count")
    div = divider | (fraction << 20)
    conf = (1 << 31) | (2 << 24) | 96
    vm.write(CLKDIV, div)
    vm.write(CONF1, conf)
    vm.write(ENA, FULL | TIMEOUT)
    need(vm.read(CLKDIV) == div and vm.read(CONF1) == conf, "UART register echo")
    irq(0)

    # Isolate timeout delivery from refill by sending exactly one FIFO.
    block = bytes(range(CAPACITY))
    serial.sendall(block)
    wait_for(count, CAPACITY)
    need(vm.read(MEM_RX) == 0, "Full FIFO must report equal pointers")
    irq(FULL)
    need(drain(32) == block[:32], "FIFO prefix")
    irq(FULL)
    need(drain(1) == block[32:33] and count() == 95, "Threshold crossing")
    need(vm.read(MEM_RX) == 95 << 13, "Partial FIFO pointer")
    irq(0)
    step(deadline - 1)
    irq(0)
    step(1)
    irq(TIMEOUT)
    vm.write(ENA, FULL)
    irq(TIMEOUT, FULL)
    vm.write(ENA, FULL | TIMEOUT)
    irq(TIMEOUT)
    vm.write(CLR, TIMEOUT)
    irq(0)
    need(drain(95) == block[33:], "FIFO suffix")

    # A new byte rearms an ordinary partial-FIFO timeout in either mode.
    serial.sendall(b"x")
    wait_for(count, 1)
    step(idle - 1)
    serial.sendall(b"y")
    wait_for(count, 2)
    step(idle - 1)
    irq(0)
    step(1)
    irq(TIMEOUT)
    vm.write(CONF1, 96)
    irq(0)
    need(drain(2) == b"xy", "Short receive")

    # Queue more than the FIFO can hold. Free one slot, then drain whole
    # windows. In fast mode every refill must work at the same virtual time.
    payload = bytes((i * 73 + i // 128) & 255 for i in range(4 * CAPACITY + 37))
    received = bytearray()
    start = step(0)
    serial.sendall(payload)
    wait_for(count, CAPACITY)
    irq(FULL)
    for n in (1, CAPACITY, CAPACITY, CAPACITY, CAPACITY):
        received.extend(drain(n))
        left = len(payload) - len(received)
        if not fast:
            step(hold - 1)
            need(count() == CAPACITY - n, "Early refill during baud hold")
            step(1)
        wait_for(count, min(CAPACITY, left))
        irq(FULL if left >= CAPACITY else 0)
        if left < CAPACITY:
            received.extend(drain(left))
            break
    elapsed = step(0) - start
    need(elapsed == (0 if fast else 5 * hold), "Unexpected virtual refill time")
    step(hold + 10_000_000)
    need(count() == 0, "Trailing bytes")
    irq(0)
    crc = zlib.crc32(received)
    need(crc == zlib.crc32(payload) and received == payload, "RX order or CRC32")
    return dict(model_baud=baud, full_timeout_ns=deadline, partial_timeout_ns=idle,
                stream_bytes=len(received), crc32=f"{crc:08x}", stream_virtual_ns=elapsed)


@contextmanager
def listener():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        sock.listen(1)
        sock.settimeout(4)
        yield sock, f"tcp:127.0.0.1:{sock.getsockname()[1]}"


def run(exe, rom, folder, mode):
    folder.mkdir()
    name = "uart-rx-" + uuid.uuid4().hex
    fast = mode == "on"
    with listener() as (uart, serial_arg), listener() as (control, qmp_arg):
        command = [str(exe), "-L", str(rom), "-name", name,
                   "-machine", "esp32,audiodev=quiet", "-smp", "2", "-accel", "qtest",
                   "-nic", "none", "-display", "none", "-monitor", "none",
                   "-serial", serial_arg, "-audiodev", "none,id=quiet",
                   "-qtest", "stdio", "-qtest-log", "none", "-qmp", qmp_arg]
        if mode in ("on", "off"):
            command.extend(["-global", f"driver=esp_soc.uart,property=fast-rx,value={mode}"])
        vm = StoppedQTest(command, folder)
        vm.deadline = time.monotonic() + 20
        quit_ok = False
        try:
            vm.read(STATUS)
            with control.accept()[0] as conn, uart.accept()[0] as serial:
                conn.settimeout(3)
                serial.settimeout(3)
                with conn.makefile("rwb") as stream:
                    need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                    qmp(stream, "qmp_capabilities")
                    need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                    if mode != "baseline":
                        value = qmp(stream, "qom-get", path="/machine/soc/uart0",
                                    property="fast-rx")
                        need(value is fast, "UART0 property")
                    vm.write(FIFO, 0xa5)
                    need(serial.recv(1) == b"\xa5", "UART0 TX")
                    cases = [exercise(vm, serial, fast, 400, 0)]
                    qmp(stream, "system_reset")
                    wait_for(lambda: vm.read(CLKDIV), 0x2b6)
                    need(vm.read(ENA) == 0 and vm.read(CONF1) == 0, "UART reset")
                    cases.append(exercise(vm, serial, fast, 173, 10))
                    qmp(stream, "quit")
                    quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            vm.close()
        # StoppedQTest normally terminates its child. Here we requested QMP quit.
        errors = [e for e in vm.errors if not (
            quit_ok and e == "QEMU exited before owner cleanup")]
        need(quit_ok and not errors and vm.eof.is_set(), f"VM cleanup {errors}")
        return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("qemu", "rom-dir", "out"):
        parser.add_argument("--" + option, type=Path, required=True)
    parser.add_argument("--baseline", type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    rom, exe = args.rom_dir.resolve(), args.qemu.resolve()
    inputs = {"candidate": exe, **{name: rom / name for name in ROM_NAMES}}
    if args.baseline:
        inputs["baseline"] = args.baseline.resolve()
    hashes = {name: digest(path) for name, path in inputs.items()}
    results = {}
    if args.baseline:
        results["baseline"] = run(inputs["baseline"], rom, out / "baseline", "baseline")
    for mode in ("default", "off", "on"):
        results[mode] = run(exe, rom, out / mode, mode)
    for mode in ("off", "baseline"):
        if mode in results:
            need(results[mode] == results["default"], f"Default differs from {mode}")
    need(all(digest(path) == hashes[name] for name, path in inputs.items()), "Inputs changed")
    report = dict(sha256=hashes, timing="QTest virtual nanoseconds", cases=results)
    text = json.dumps(report, indent=2)
    (out / "report.json").write_text(text + "\n", encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
