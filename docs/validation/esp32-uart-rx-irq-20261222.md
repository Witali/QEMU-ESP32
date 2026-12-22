# Classic ESP32 UART RX interrupts, 22 December 2026

## Register contract

The [ESP32 TRM v5.9, register 19.5](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=329)
restricts acknowledgement of the two receive interrupts independently.
The low and high receive counts form one occupancy value. Here the
single 128-byte FIFO holds the entire count, including the full case
where the emulated read and write pointers compare equal.

* Clear TOUT only on a write of one with zero bytes pending. Neither a
  refill nor masking acknowledges an interrupt. Draining the FIFO cancels
  the pending timer and leaves any already latched interrupt for software.
* Assert FULL above the programmed threshold and accept a write of one
  below it. Equality preserves the previous status. See
  [register 19.10](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=334)
  for the low seven bits and reset threshold of 96. For the upper bits
  use RX_MEM_FULL_THRHD at 27–25 per
  [register 19.23](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=340)
  and the [ESP-IDF register definitions](https://github.com/espressif/esp-idf/blob/master/components/soc/esp32/register/soc/uart_reg.h#L1014-L1019).
  The prose for 19.10
  names the flow-control extension instead, which has its own field at
  17–15.

The changes select the classic UART type. C3 and S3 retain their
previous interrupt behavior. Existing clock, baud calculation, paced
hold, fast RX selection and FIFO capacity remain unchanged.

## Reproduction

The [UART QTest](../../tools/test_esp32_uart_rx.py) uses stopped CPUs,
UART0 loopback TCP, QMP and a manually stepped virtual clock. Run it
with `--qemu EXE --rom-dir ROM_DIR --out NEW_DIR --tail-only`.
Each synthetic payload ends with two bytes beyond a whole number of
128-byte windows. After the final full snapshot, the test reads two
bytes and waits until both slots refill before reading the remaining
126 bytes in the snapshot. It writes FULL and TOUT together either
one virtual nanosecond before the deadline or just after expiry at
the deadline. The test checks RAW, ST, both DPORT banks, two additional
idle periods, byte order, CRC32 and successful acknowledgement after drain.

The pre-fix executable from [RX02](esp32-uart-rx-20261220.md) was
`0484b6f6ac4156dc689aa19d0c3d6cc73408df1bd8b38c21b45129031b32862f`.
Test commit `b1274a7455e98f83e4a5f64f8bf75aef5e1eb0eb` reproduced lost
notifications. The owner reported failure (1), QEMU exited normally
(0), all eight input checks matched and no descendants remained.
The original receipt digest is
`e3884403785f81980299b61268c2eaa47812ec694238732e3cf8b3ef453dfa50`.

| Bytes | Clear relative to expiry | Original TOUT | Fixed TOUT | CRC32 |
| ---: | --- | --- | --- | --- |
| 130 | Before | Set | Set | `95be11f5` |
| 130 | After | Lost | Set | `95be11f5` |
| 514 | After | Lost | Set | `a833e966` |

## Corrected build

The private incremental build replaced only the UART object in the
RX02 link inputs. It used the full 438-file dependency set, redirecting
the modified source and its byte-identical local trace header to the
new checkout. The retained RX02 binary and both ROMs stayed unchanged.

| Input or result | Git commit or SHA-256 |
| --- | --- |
| Implementation | `f9c3401aa63277e3a562d1d727c74de0c430180f` |
| UART source on disk | `629583ff57abd74bc7621e9ab48cc6bdfc85514133fd4d56ebe6c46c9faea8d0` |
| Test source on disk | `8ca37f3194098b3976c609b0580fdc65aec3ffc81ba87410b884f2ee7e6ad384` |
| UART object | `cff3da4e72b3531ab1033e2acce38eedba3f77143426653ec9e941a0478fcd96` |
| Link response | `9ab6c57dee240ca4ff4df82e3eae98f3a3b11ba07b7e64e0ca510cbc6cc6acfd` |
| Candidate executable | `c2238c8aa9c420f24e9479ca2e6942bd60f16ddc11b9091aeedc9bb8c9fbcfa6` |
| Tail report | `2a66a11f776e1abdaddc47c4b36d6baef6d224971d27337d559748b52d09392e` |
| Compatibility report | `948e07ed0db03ed5babaf5e48705424e91ae3b1abb9fa82ea84c3bf015b0e88c` |
| Private stage log | `7f050cbe10b38bd9ad1401a5bc108bc4b175f2df316499f0c1d90e66538b217d` |

The IDLE priority owner, compile, link and both test controllers exited
zero. Each stage had one trailing Job entry at immediate child exit and
zero descendants after verification. All 2,978 / 2,980 / 2,981 / 2,982
respective input checks matched. All five stopped VMs reached normal
QMP quit and stdout EOF.

For compatibility, replace `--tail-only` with `--baseline OLD_EXE` and
use another fresh output directory. Only the original paced control
uses the prior reset and acknowledgement expectations. The three
candidate modes check the corrected boundary, timer cancellation,
refill, masking and reset. Each mode passed both dividers with all
549 bytes in order and CRC32 `5e131089`. Default and explicit off
matched the original paced control's virtual refill waits of 64,000,000
and 27,780,065 ns. Fast RX had zero virtual refill wait at both dividers.

These results isolate an interrupt loss in the model. They do not
establish the cause of a particular application failure. No firmware,
TCG workload or board was run by this test.

## PowerManga Match4 integration

A separate normal-boot Xtensa TCG run of the candidate with two guest
cores and fast RX completed **596 of 596 groups**. The previous run
had stopped after 92 complete groups, during zero-based group 92.
The same 514-byte payload in that group now produced all 18 rows and
144 calls. This establishes a successful repeat on the corrected model.
The original failure did not capture the UART state at the fault.

The comparison used the same 4 MiB Flash image, bootloader, application,
ELF, ROMs, dataset, guest baud of 460800 and deadlines. The host recorded
additional diagnostic metadata. The command matched after allowing for
the candidate path, fresh image path and ephemeral loopback ports.

| Independent checks | Result |
| --- | ---: |
| Target startup checks per decoder, six decoders | 13,514 |
| Dataset bytes accounted for | 13,725,743 |
| Rows in group, round and decoder order | 10,728 |
| Selected calls plus preflight calls | 85,824 + 3,576 |
| Checked calls | 89,400 |
| Recomputed totals matching the guest | 36 of 36 |
| Input hashes rechecked after the run | 2,856 of 2,856 |

The independent pass verified the group headers and offsets against
the dataset, checked the row sizes and raw fallbacks, and recomputed
the totals, extrema, peak groups and means. Both completion records
were present. QEMU and its controller exited zero. The process group
drained naturally to zero. The host session took 352.391 seconds,
including boot and transfers. This duration does not measure hardware
decoder speed. The private report SHA-256 is
`28da23ee81bb514cb0623cf26e7273b8c8dde9c142daa05a70d8ef8d2960929a`.
