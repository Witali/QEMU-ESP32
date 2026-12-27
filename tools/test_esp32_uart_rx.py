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


def rx_offsets(vm):
    # ESP32 TRM v5.9 register19.25: separate read/write offsets, not a count.
    value = vm.read(MEM_RX)
    return (value >> 2) & 0x7ff, (value >> 13) & 0x7ff


def wait_for(read, expected):
    # Socket dispatch is asynchronous. Never advance virtual time to poll it.
    until = time.monotonic() + 2
    while (observed := read()) != expected:
        need(time.monotonic() < until, f"Expected {expected}, got {observed}")
        time.sleep(.001)


def exercise(vm, serial, fast, divider, fraction, legacy):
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
    read_base, write_base = rx_offsets(vm)
    need(read_base == write_base, "Full FIFO must report equal pointers")
    irq(FULL)
    need(drain(32) == block[:32], "FIFO prefix")
    vm.write(CLR, FULL)
    irq(FULL)
    need(drain(1) == block[32:33] and count() == 95, "Threshold crossing")
    partial_offsets = rx_offsets(vm)
    need(partial_offsets == ((read_base + 33) % CAPACITY, write_base),
         "Partial FIFO read advance/write stability")
    irq(0 if legacy else FULL)
    vm.write(CLR, FULL)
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
    irq(0 if legacy else TIMEOUT)
    need(drain(95) == block[33:], "FIFO suffix")
    irq(0 if legacy else TIMEOUT)
    vm.write(CLR, TIMEOUT)
    irq(0)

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
    irq(0 if legacy else TIMEOUT)
    need(drain(2) == b"xy", "Short receive")
    vm.write(CLR, TIMEOUT)
    irq(0)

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
        vm.write(CLR, FULL)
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
                full_rx_offsets=[read_base, write_base], partial_rx_offsets=list(partial_offsets),
                stream_bytes=len(received), crc32=f"{crc:08x}", stream_virtual_ns=elapsed)


@contextmanager
def listener():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        sock.listen(1)
        sock.settimeout(4)
        yield sock, f"tcp:127.0.0.1:{sock.getsockname()[1]}"


def check_latches(vm, serial, stream):
    """Exercise both sides of the FULL boundary and reset a live timeout."""
    def count():
        return vm.read(STATUS) & 255

    def expect(bits):
        need(vm.read(RAW) & (FULL | TIMEOUT | OVERFLOW) == bits, "Latched RAW")
        need(vm.read(ST) == bits, "Latched ST")

    mem_conf = UART + 0x58
    conf = (1 << 31) | (2 << 24) | 3
    idle = 16 * NS // 100_000
    vm.write(CLKDIV, 400)
    vm.write(ENA, FULL | TIMEOUT)
    vm.write(CONF1, conf)
    vm.command(f"clock_step {idle}")
    expect(0)
    serial.sendall(b"abc")
    wait_for(count, 3)
    expect(0)
    vm.write(mem_conf, 1 << 25)
    need(vm.read(mem_conf) & (7 << 25) == 1 << 25, "High FULL threshold")
    serial.sendall(b"d")
    wait_for(count, 4)
    expect(0)
    vm.write(mem_conf, 0)
    expect(FULL)
    vm.write(CLR, FULL)
    expect(FULL)
    need(vm.read(FIFO) == ord("a"), "Read down to threshold")
    vm.write(CLR, FULL)
    expect(FULL)
    need(vm.read(FIFO) == ord("b"), "Read below threshold")
    expect(FULL)
    vm.command(f"clock_step {idle}")
    expect(FULL | TIMEOUT)
    vm.write(CLR, FULL | TIMEOUT)
    expect(TIMEOUT)
    serial.sendall(b"e")
    wait_for(count, 3)
    expect(TIMEOUT)
    need(bytes(vm.read(FIFO) for _ in range(3)) == b"cde", "Pending RX order")
    expect(TIMEOUT)
    vm.write(CLR, TIMEOUT)
    vm.command(f"clock_step {idle}")
    expect(0)
    serial.sendall(b"f")
    wait_for(count, 1)
    vm.command(f"clock_step {idle}")
    expect(TIMEOUT)
    serial.sendall(b"g")
    wait_for(count, 2)
    qmp(stream, "system_reset")
    wait_for(lambda: vm.read(CLKDIV), 0x2b6)
    need(vm.read(ENA) == 0 and vm.read(CONF1) == 96 and count() == 0, "RX reset")
    vm.write(ENA, FULL | TIMEOUT)
    expect(0)
    vm.command(f"clock_step {idle}")
    expect(0)


def refill_tail(vm, serial, length, late):
    """Refill while the ISR drains a snapshot, then acknowledge both RX bits."""
    baud = (40_000_000 << 4) // ((173 << 4) + 10)
    idle = 13 * 8 * NS // baud

    def count():
        return vm.read(STATUS) & 255

    def irq():
        raw = vm.read(RAW) & (FULL | OVERFLOW | TIMEOUT)
        need(not raw & OVERFLOW and vm.read(ST) == raw, "RX mask or overflow")
        for address in (0x3ff000f0, 0x3ff000fc):
            need(bool(vm.read(address) & 4) == bool(raw), "UART0 IRQ line")
        return raw

    vm.write(CLKDIV, (10 << 20) | 173)
    vm.write(CONF1, (1 << 31) | (13 << 24) | 120)
    vm.write(ENA, FULL | TIMEOUT)
    need(count() == 0 and irq() == 0, "Dirty initial RX state")
    payload = bytes((i * 73 + i // CAPACITY) & 255 for i in range(length))
    received = bytearray()
    serial.sendall(payload)
    wait_for(count, CAPACITY)
    while length - len(received) > CAPACITY + 2:
        received.extend(vm.read(FIFO) for _ in range(CAPACITY))
        wait_for(count, CAPACITY)
        vm.write(CLR, FULL | TIMEOUT)

    snapshot = count()
    need(snapshot == CAPACITY and irq() == FULL, "Full RX snapshot")
    received.extend(vm.read(FIFO) for _ in range(2))
    wait_for(count, CAPACITY)  # Prove both final bytes arrived before INT_CLR.
    received.extend(vm.read(FIFO) for _ in range(snapshot - 2))
    read_offset, write_offset = rx_offsets(vm)
    need(count() == 2 and (write_offset - read_offset) % CAPACITY == 2,
         "Residual RX count/pointer distance")
    vm.command(f"clock_step {idle - 1}")
    need(not irq() & TIMEOUT, "Early timeout")
    if late:
        vm.command("clock_step 1")
        need(irq() & TIMEOUT, "Missing timeout before acknowledgement")
    vm.write(CLR, FULL | TIMEOUT)
    if not late:
        need(irq() == 0, "Unexpected IRQ before deadline")
        vm.command("clock_step 1")
    after = irq()
    vm.command(f"clock_step {2 * idle}")
    need(count() == 2 and irq() == after, "Unstable RX state")
    received.extend(vm.read(FIFO) for _ in range(2))
    vm.write(CLR, FULL | TIMEOUT)
    need(count() == 0 and irq() == 0, "Empty RX acknowledgement")
    crc = zlib.crc32(received)
    need(received == payload and crc == zlib.crc32(payload), "Tail order or CRC")
    return dict(length=length, late=late, tail=2, irq=after, crc32=f"{crc:08x}")


def run(exe, rom, folder, mode, *, tail_only=False):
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
                    if tail_only:
                        need(fast, "Refill within one virtual instant requires fast RX")
                        cases = [refill_tail(vm, serial, length, late) for length, late
                                 in ((130, False), (130, True), (514, True))]
                    else:
                        legacy = mode == "baseline"
                        cases = [exercise(vm, serial, fast, 400, 0, legacy)]
                        if legacy:
                            qmp(stream, "system_reset")
                            wait_for(lambda: vm.read(CLKDIV), 0x2b6)
                            need(vm.read(ENA) == 0 and vm.read(CONF1) == 0, "UART reset")
                        else:
                            check_latches(vm, serial, stream)
                        cases.append(exercise(vm, serial, fast, 173, 10, legacy))
                    qmp(stream, "quit")
                    quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            vm.close(expected_exit=quit_ok)
        need(quit_ok and not vm.errors and vm.eof.is_set(), f"VM cleanup {vm.errors}")
        return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("qemu", "rom-dir", "out"):
        parser.add_argument("--" + option, type=Path, required=True)
    parser.add_argument("--baseline", type=Path,
                        help="Pre-fix paced control with legacy IRQ and reset semantics")
    parser.add_argument("--tail-only", action="store_true",
                        help="Only run the fast RX timeout acknowledgement test")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    rom, exe = args.rom_dir.resolve(), args.qemu.resolve()
    inputs = {"candidate": exe, **{name: rom / name for name in ROM_NAMES}}
    if args.tail_only:
        need(not args.baseline, "Tail test needs one fast RX executable")
    if args.baseline:
        inputs["baseline"] = args.baseline.resolve()
    hashes = {name: digest(path) for name, path in inputs.items()}
    results = {}
    if args.baseline:
        results["baseline"] = run(inputs["baseline"], rom, out / "baseline", "baseline")
    for mode in (("on",) if args.tail_only else ("default", "off", "on")):
        results[mode] = run(exe, rom, out / mode, mode, tail_only=args.tail_only)
    for mode in ("off", "baseline"):
        if mode in results:
            need(results[mode] == results["default"], f"Default differs from {mode}")
    need(all(digest(path) == hashes[name] for name, path in inputs.items()), "Inputs changed")
    report = dict(sha256=hashes, timing="QTest virtual nanoseconds", cases=results,
                  irq_contract={m: "legacy" if m == "baseline" else "ESP32 TRM 19.5"
                                for m in results})
    text = json.dumps(report, indent=2)
    (out / "report.json").write_text(text + "\n", encoding="utf-8")
    print(text)
    if args.tail_only:
        need(all(row["irq"] == TIMEOUT for row in results["on"]),
             "RX timeout lost with two unread bytes")


if __name__ == "__main__":
    main()
