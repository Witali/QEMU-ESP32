# ESP pin capabilities for external device wiring

Reference date: 2026-12-30. Scope: the eleven ESP machine models present in this
fork. These are silicon capabilities, not a claim that QEMU implements every
listed function. GPIO numbers identify SoC pads; they are not package lead,
module pad, development-board header or Arduino `D` numbers.

Select the exact chip revision, package and board/module before selecting pins.
An internal Flash/PSRAM connection or an unbonded pad can make a silicon function
unavailable externally. Board wiring can reserve further pins. The source
revisions and printed page numbers below identify the documentation read; the
linked vendor URLs can subsequently change.

## Reading the tables

`G` means digital input/output/high impedance plus the chip's GPIO Matrix routes.
It permits only peripheral signals actually listed for that chip's matrix, with
the appropriate input/output enables and open-drain setting. It does not make
analog, USB PHY, memory, dedicated SD/MMC or MIPI signals arbitrarily routable.
`I` means input only. `F0`... denote direct IO_MUX selections, not bus numbers.
Unlisted direct selections are not approved by this reference. A dash means no
additional function recorded here, not a tested emulation result.

For output-capable matrix pins, SPI clock/MOSI/CS, UART TX, PWM and similar
outputs can use the matrix when the peripheral permits it. MISO/RX need input
capability. I2C SDA/SCL need suitable bidirectional/open-drain behavior and line
pull-ups; an input-only pin cannot drive either line. Multiple I2C addresses,
separate SPI CS signals and ordered shift-register chains are separate wiring
properties, independent of the DLL that supplies a device type.

The tables group pins only where the stated rule covers every member. Ranges
include both endpoints. Analog and low-power alternatives are separate from the
digital mux; their names do not imply simultaneous independent pad ownership.

## ESP8266EX (`esp8266`)

Source: [ESP8266EX datasheet v7.1](https://documentation.espressif.com/0a-esp8266ex_datasheet_en.pdf),
Table 2-1, printed pp. 4-6; Tables 4-1 through 4-6, pp. 13-15.
This chip has fixed mux alternatives, not the ESP32 GPIO Matrix. All GPIO0-15
support ordinary digital input/output; GPIO16 belongs to the RTC path.

| GPIO | Additional digital modes | Constraint |
| --- | --- | --- |
| 0 | SPI_CS2 | Boot strap |
| 1 | UART0 TX; SPI_CS1 | Boot/programming output |
| 2 | UART1 TX; I2S output WS | Boot strap |
| 3 | UART0 RX; I2S output DATA | Programming input |
| 4-5 | GPIO | Software I2C can use suitable GPIOs |
| 6 | SPI CLK; SDIO CLK | Flash wiring |
| 7 | SPI Q/MISO; SDIO DATA0 | Flash wiring |
| 8 | SPI D/MOSI; SDIO DATA1; UART1 RX | Flash wiring |
| 9 | SPI/HSPI HD; SDIO DATA2 | Flash wiring |
| 10 | SPI/HSPI WP; SDIO DATA3 | Flash wiring |
| 11 | SPI CS0; SDIO CMD | Flash wiring |
| 12 | HSPI MISO; I2S input DATA | Fixed alternate routes |
| 13 | HSPI MOSI; UART0 CTS; I2S input BCK | Fixed alternate routes |
| 14 | HSPI CLK; I2S input WS | Fixed alternate routes |
| 15 | HSPI CS; UART0 RTS; I2S output BCK | Boot strap |
| 16 | RTC GPIO; deep-sleep wake connection | Separate RTC registers |
| TOUT | ADC input | Not a digital GPIO |

## ESP32 (`esp32`)

Source: [ESP32 datasheet v5.3](https://documentation.espressif.com/esp32_datasheet_en.pdf),
Table 2-1 pp. 14-15, section 2.3.1 p. 17, Appendix A.4 p. 69.
GPIO20,24,28-31 do not occur in that package pin list. `G` selects F2;
direct peripheral alternatives are shown without reproducing the complete
register table. The six GPIO34-39 inputs have no internal pull-up/down.

| GPIO | Digital | Direct alternatives / fixed analog functions |
| --- | --- | --- |
| 0 | G | CLK_OUT1; EMAC_TX_CLK; ADC2_CH1; TOUCH1 |
| 1 | G | UART0 TX; CLK_OUT3; EMAC_RXD2 |
| 2 | G | HSPI WP; HS2/SD DATA0; ADC2_CH2; TOUCH2 |
| 3 | G | UART0 RX; CLK_OUT2 |
| 4 | G | HSPI HD; HS2/SD DATA1; EMAC_TX_ER; ADC2_CH0; TOUCH0 |
| 5 | G | VSPI CS0; HS1 DATA6; EMAC_RX_CLK |
| 6 | G | SPI CLK; SD/HS1 CLK; UART1 CTS |
| 7 | G | SPI Q; SD/HS1 DATA0; UART2 RTS |
| 8 | G | SPI D; SD/HS1 DATA1; UART2 CTS |
| 9 | G | SPI HD; SD/HS1 DATA2; UART1 RX |
| 10 | G | SPI WP; SD/HS1 DATA3; UART1 TX |
| 11 | G | SPI CS0; SD/HS1 CMD; UART1 RTS |
| 12 | G | MTDI; HSPI MISO; HS2/SD DATA2; EMAC_TXD3; ADC2_CH5; TOUCH5 |
| 13 | G | MTCK; HSPI MOSI; HS2/SD DATA3; EMAC_RX_ER; ADC2_CH4; TOUCH4 |
| 14 | G | MTMS; HSPI CLK; HS2/SD CLK; EMAC_TXD2; ADC2_CH6; TOUCH6 |
| 15 | G | MTDO; HSPI CS0; HS2/SD CMD; EMAC_RXD3; ADC2_CH3; TOUCH3 |
| 16-17 | G | UART2 RX/TX; HS1 DATA4/5; EMAC clock outputs |
| 18 | G | VSPI CLK; HS1 DATA7 |
| 19 | G | VSPI MISO; UART0 CTS; EMAC_TXD0 |
| 21 | G | VSPI HD; EMAC_TX_EN |
| 22 | G | VSPI WP; UART0 RTS; EMAC_TXD1 |
| 23 | G | VSPI MOSI; HS1 STROBE |
| 25-26 | G | ADC2_CH8/9; DAC1/2; EMAC_RXD0/1 |
| 27 | G | ADC2_CH7; TOUCH7; EMAC_RX_DV |
| 32-33 | G | ADC1_CH4/5; TOUCH9/8; XTAL32K P/N |
| 34-35 | I | ADC1_CH6/7 |
| 36-39 | I | ADC1_CH0-3 |

Straps: GPIO0,2,5,12,15. Flash commonly occupies 6-11; PSRAM/module variants
can also occupy 16-17. RTC GPIOs are 0,2,4,12-15,25-27,32-39; their RTC indices
differ from GPIO numbers. Package exposure of 37/38 must be checked.

## ESP32-C2 / ESP8684 (`esp32c2`)

Source: [ESP8684 datasheet v2.3](https://documentation.espressif.com/esp8684_datasheet_en.pdf),
Tables 4 and 6 pp. 15-17; boot configuration section p. 23.
ESP8684 is the documented C2 family. Its fourteen external GPIOs are 0-10,18-20;
GPIO11-17 are not additional freely available package pins. F1 is `G` throughout.

| GPIO | Direct IO_MUX alternatives | Analog / restriction |
| --- | --- | --- |
| 0-1 | F0=GPIO | ADC1_CH0/1 |
| 2 | F0=GPIO; F2=FSPIQ | ADC1_CH2 |
| 3 | F0=GPIO | ADC1_CH3 |
| 4 | F0=MTMS; F2=FSPIHD | ADC1_CH4 |
| 5 | F0=MTDI; F2=FSPIWP | JTAG input |
| 6 | F0=MTCK; F2=FSPICLK | JTAG input |
| 7 | F0=MTDO; F2=FSPID | JTAG output |
| 8-9 | F0=GPIO | Straps |
| 10 | F0=GPIO; F2=FSPICS0 | SPI CS |
| 18 | F0=GPIO | No C3 USB inference |
| 19 | F0=UART0 RX | UART input |
| 20 | F0=UART0 TX | UART output |

## ESP32-C3 (`esp32c3`)

Source: [ESP32-C3 datasheet v2.5](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf),
Tables 2-4/2-6 pp. 19-21 and section 2.3.3 pp. 22-23.
F1 is `G` on GPIO0-21. Exposed pin count and Flash pads depend on ordering code;
FH4X/FH4AZ expose sixteen GPIOs. Straps are GPIO2,8,9.

| GPIO | Direct IO_MUX alternatives | Analog / restriction |
| --- | --- | --- |
| 0-1 | F0=GPIO | ADC1_CH0/1; XTAL32K P/N |
| 2 | F0=GPIO; F2=FSPIQ | ADC1_CH2; strap |
| 3 | F0=GPIO | ADC1_CH3 |
| 4 | F0=MTMS; F2=FSPIHD | ADC1_CH4 |
| 5 | F0=MTDI; F2=FSPIWP | ADC2_CH0 |
| 6 | F0=MTCK; F2=FSPICLK | JTAG |
| 7 | F0=MTDO; F2=FSPID | JTAG |
| 8-9 | F0=GPIO | Straps |
| 10 | F0=GPIO; F2=FSPICS0 | SPI CS |
| 11 | F0=GPIO | VDD_SPI role requires board/power check |
| 12-17 | F0=SPIHD,WP,CS0,CLK,D,Q respectively | Flash reservation |
| 18-19 | F0=GPIO | USB Serial/JTAG D-/D+ |
| 20-21 | F0=UART0 RX/TX respectively | Console/programming |

RTC-domain GPIO0-5 support the documented low-power/wakeup path. USB PHY routes
are fixed, and using 18/19 as GPIO disconnects that USB function.

## ESP32-S3 (`esp32s3`)

Source: [ESP32-S3 datasheet v2.2](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf),
Tables 2-4/2-6/2-8 pp. 21-24; restrictions pp. 25-26.
F1 is `G` on 0-21,26-48; 22-25 are absent. Straps: 0,3,45,46.

| GPIO | Direct alternatives beyond GPIO | Analog / RTC |
| --- | --- | --- |
| 0 | — | RTC0 |
| 1-7 | — | RTCn; TOUCHn; ADC1_CH(n-1) |
| 8 | F3=SUBSPICS1 | RTC8; TOUCH8; ADC1_CH7 |
| 9 | F3=SUBSPIHD; F4=FSPIHD | RTC9; TOUCH9; ADC1_CH8 |
| 10 | F2=FSPIIO4; F3=SUBSPICS0; F4=FSPICS0 | RTC10; TOUCH10; ADC1_CH9 |
| 11 | F2=FSPIIO5; F3=SUBSPID; F4=FSPID | RTC11; TOUCH11; ADC2_CH0 |
| 12 | F2=FSPIIO6; F3=SUBSPICLK; F4=FSPICLK | RTC12; TOUCH12; ADC2_CH1 |
| 13 | F2=FSPIIO7; F3=SUBSPIQ; F4=FSPIQ | RTC13; TOUCH13; ADC2_CH2 |
| 14 | F2=FSPIDQS; F3=SUBSPIWP; F4=FSPIWP | RTC14; TOUCH14; ADC2_CH3 |
| 15-16 | F2=UART0 RTS/CTS | RTC15/16; ADC2_CH4/5; XTAL32K P/N |
| 17-18 | F2=UART1 TX/RX; GPIO18 F3=CLK_OUT3 | RTC17/18; ADC2_CH6/7 |
| 19-20 | F2=UART1 RTS/CTS; F3=CLK_OUT2/1 | RTC19/20; ADC2_CH8/9; USB D-/D+ |
| 21 | — | RTC21 |
| 26-32 | F0=SPICS1,HD,WP,CS0,CLK,Q,D respectively | Memory bus |
| 33 | F2=FSPIHD; F3=SUBSPIHD; F4=SPIIO4 | Memory-dependent |
| 34 | F2=FSPICS0; F3=SUBSPICS0; F4=SPIIO5 | Memory-dependent |
| 35 | F2=FSPID; F3=SUBSPID; F4=SPIIO6 | Memory-dependent |
| 36 | F2=FSPICLK; F3=SUBSPICLK; F4=SPIIO7 | Memory-dependent |
| 37 | F2=FSPIQ; F3=SUBSPIQ; F4=SPIDQS | Memory-dependent |
| 38 | F2=FSPIWP; F3=SUBSPIWP | — |
| 39 | F0=MTCK; F2=CLK_OUT3; F3=SUBSPICS1 | JTAG |
| 40-41 | F0=MTDO/MTDI; F2=CLK_OUT2/1 | JTAG |
| 42 | F0=MTMS | JTAG |
| 43-44 | F0=UART0 TX/RX; F2=CLK_OUT1/2 | Console |
| 45-46 | — | Straps; v2.2 lists both I/O/T |
| 47-48 | F0=SPICLK_P/N_DIFF; F2=SUBSPICLK_P/N_DIFF | Memory clock; polarity caveat below |

Memory configuration can occupy 26-37 and change the associated IO voltage.
Check the exact Flash/PSRAM mapping in section 2.6 rather than reserving or
freeing the same pins for every S3 package. USB19/20 is a fixed PHY route.
The differential-clock polarity labels for 47/48 disagree between Table 2-4 and
the consolidated appendix in this revision; the row follows Table 2-4. Resolve
that discrepancy against the selected revision before using these clock pads.

## ESP32-C5 (`esp32c5`)

Source: [ESP32-C5 datasheet v1.5](https://documentation.espressif.com/esp32-c5_datasheet_en.pdf),
Tables 2-3/2-5/2-7 pp. 23-25 and Table 3-1 p. 33. F1 is `G` on 0-28.

| GPIO | Direct alternatives | Analog / restriction |
| --- | --- | --- |
| 0 | F0=GPIO | XTAL32K P; LP0 |
| 1 | F0=GPIO | XTAL32K N; ADC1_CH0; LP1 |
| 2 | F0=MTMS; F2=FSPIQ | ADC1_CH1; LP2; strap |
| 3 | F0=MTDI | ADC1_CH2; LP3; strap; F2 name blank in v1.5 |
| 4 | F0=MTCK; F2=FSPIHD | ADC1_CH3; LP4 |
| 5 | F0=MTDO; F2=FSPIWP | ADC1_CH4; LP5 |
| 6 | F0=GPIO; F2=FSPICLK | ADC1_CH5; LP6 |
| 7 | F0=SDIO_DATA1; F2=FSPID | Strap |
| 8-9 | F0=SDIO_DATA0/CLK | Comparator0/1 |
| 10 | F0=SDIO_CMD; F2=FSPICS0 | — |
| 11-12 | F0=UART0 TX/RX | Console |
| 13-14 | F0=SDIO_DATA3/2 | USB D-/D+ |
| 15-18 | F0=SPICS1,CS0,Q,WP | Flash/PSRAM |
| 19 | F0=GPIO | VDD_SPI |
| 20-22 | F0=SPIHD,CLK,D | Flash/PSRAM |
| 23-24 | F0=GPIO | — |
| 25-28 | F0=GPIO | Straps |

LP alternatives: GPIO0/1 DTR/DSR, 2/3 RTS/CTS or LP I2C SDA/SCL, 4/5 LP UART
RX/TX. LP UART flow control and LP I2C share pads. Do not copy C3 UART/USB or
SPI pin numbers into C5. The unnamed F2 cell on GPIO3 is not an approved route.

## ESP32-C6 (`esp32c6`)

Source: [ESP32-C6 datasheet v1.6](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf),
Tables 2-4/2-5/2-7/2-9 pp. 20-23; restrictions p. 25. F1 is `G`.
QFN40 exposes 0-13,15-30; QFN32 exposes 0-9,12-23. GPIO14 is QFN32-only in these
tables; GPIO10/11,24-30 are QFN40-only.

| GPIO | Direct alternatives | Analog / restriction |
| --- | --- | --- |
| 0-1 | F0=GPIO | ADC1_CH0/1; XTAL32K P/N; LP0/1 |
| 2 | F0=GPIO; F2=FSPIQ | ADC1_CH2; LP2 |
| 3 | F0=GPIO | ADC1_CH3; LP3 |
| 4 | F0=MTMS; F2=FSPIHD | ADC1_CH4; LP4; strap |
| 5 | F0=MTDI; F2=FSPIWP | ADC1_CH5; LP5; strap |
| 6 | F0=MTCK; F2=FSPICLK | ADC1_CH6; LP6 |
| 7 | F0=MTDO; F2=FSPID | LP7 |
| 8-9 | F0=GPIO | Straps |
| 10-11 | F0=GPIO | QFN40 |
| 12-13 | F0=GPIO | USB D-/D+ |
| 14 | F0=GPIO | QFN32 |
| 15 | F0=GPIO | Strap |
| 16-17 | F0=UART0 TX/RX; F2=FSPICS0/1 | Console |
| 18-21 | F0=SDIO CMD,CLK,DATA0,DATA1; F2=FSPICS2-5 | SDIO |
| 22-23 | F0=SDIO DATA2/3 | SDIO |
| 24-26 | F0=SPICS0,Q,WP | Flash; QFN40 |
| 27 | F0=GPIO | VDD_SPI; QFN40 |
| 28-30 | F0=SPIHD,CLK,D | Flash; QFN40 |

LP0-7 map to LP UART DTR,DSR,RTS,CTS,RX,TX and LP I2C SDA,SCL respectively.
GPIO27 can serve as GPIO only when Flash power is supplied externally.

## ESP32-C61 (`esp32c61`)

Source: [ESP32-C61 datasheet v1.1](https://documentation.espressif.com/esp32-c61_datasheet_en.pdf),
Tables 2-3/2-4/2-6 pp. 18-21; Table 3-1 p. 28. F1 is `G` on 0-29.

| GPIO | Direct alternatives | Analog / restriction |
| --- | --- | --- |
| 0-1 | F0=GPIO | XTAL32K P/N; GPIO1 ADC1_CH0; LP0/1 |
| 2 | F0=GPIO; F2=FSPIQ | LP2 |
| 3 | F0=MTMS; F2=FSPIHD | ADC1_CH1; LP3; strap |
| 4 | F0=MTDI; F2=FSPIWP | ADC1_CH2; LP4; strap |
| 5 | F0=MTCK | ADC1_CH3; LP5 |
| 6 | F0=MTDO; F2=FSPICLK | LP6 |
| 7 | F0=GPIO; F2=FSPID | Strap |
| 8 | F0=GPIO; F2=FSPICS0 | Comparator0; strap |
| 9 | F0=GPIO | Comparator1; strap |
| 10-11 | F0=UART0 RX/TX | Console |
| 12-13 | F0=GPIO | USB D-/D+ |
| 14-17 | F0=SPICS1,CS0,Q,WP | Memory/package dependent |
| 18 | F0=GPIO | VDD_SPI/package dependent |
| 19-21 | F0=SPIHD,CLK,D | Memory/package dependent |
| 22-23 | F0=SDIO DATA2/3 | — |
| 24 | F0=GPIO | — |
| 25-28 | F0=SDIO CMD,CLK,DATA0,DATA1 | — |
| 29 | F0=GPIO | — |

LP0-6 have LP GPIO function F0. Several memory pads are NC for specific ordering
codes; use the package-specific pin overview. C61 is not pin-identical to C6.

## ESP32-H2 (`esp32h2`)

Source: [ESP32-H2 datasheet v1.3](https://documentation.espressif.com/esp32-h2_datasheet_en.pdf),
Tables 2-3/2-5 pp. 15-17; Table 3-1 p. 22. The current FH2S/FH4S QFN32 list
exposes nineteen GPIOs: 0-5,8-14,22-27. F1 is `G` on those pins.

| GPIO | Direct alternatives | Analog / restriction |
| --- | --- | --- |
| 0 | F0=GPIO; F2=FSPIQ | — |
| 1 | F0=GPIO; F2=FSPICS0 | ADC1_CH0 |
| 2 | F0=MTMS; F2=FSPIWP | ADC1_CH1 |
| 3 | F0=MTDO; F2=FSPIHD | ADC1_CH2 |
| 4 | F0=MTCK; F2=FSPICLK | ADC1_CH3 |
| 5 | F0=MTDI; F2=FSPID | ADC1_CH4 |
| 8-9 | F0=GPIO | Straps |
| 10-11 | F0=GPIO | Comparator0/1 |
| 12 | F0=GPIO | — |
| 13-14 | F0=GPIO | XTAL32K P/N |
| 22 | F0=GPIO | — |
| 23-24 | F0=UART0 RX/TX; F2=FSPICS1/2 | Console |
| 25 | F0=GPIO; F2=FSPICS3 | Strap |
| 26-27 | F0=GPIO; F2=FSPICS4/5 | USB D-/D+ |

Earlier H2 material describes other pad counts. Do not expose GPIO6/7 or 15-21
as package GPIOs for the current ordering codes without another pin document.

## ESP32-H4 (`esp32h4`)

Source: [ESP-IDF v6.1 GPIO Summary](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32h4/api-reference/peripherals/gpio.html#gpio-summary)
and [v6.1 external JTAG selection](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32h4/api-guides/jtag-debugging/configure-other-jtag.html).
The full revisioned datasheet/TRM pin table was not retrieved in this audit.
Accordingly this table records the verified capability groups, not numeric
direct mux selections or a complete strap/package map. All 0-39 have `G`.

| GPIO | Additional verified capability | Restriction / unresolved detail |
| --- | --- | --- |
| 0-5 | LP_GPIO0-5 | Direct alternate functions require datasheet |
| 6-12 | SPI0/1 memory | Flash/PSRAM reservation |
| 13-14 | USB Serial/JTAG D-/D+ | Fixed PHY route |
| 15-27 | Digital matrix | Direct mux/package details unverified |
| 28-31 | ADC1_CH0-3; external JTAG group | Exact mux selections unverified |
| 32 | ADC1_CH4 | Direct mux details unverified |
| 33-35 | Digital matrix | Package/strap details unverified |
| 36 | JTAG-source strap | Remaining strap set unverified |
| 37-39 | Digital matrix | Package/strap details unverified |

Do not fill these gaps using H2, C6 or inherited QEMU register layouts. A new H4
device wiring profile must resolve the exact package and needed mux cells first.

## ESP32-P4 (`esp32p4`)

Source: [ESP32-P4 pre-release datasheet v0.7](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf),
Tables 2-3/2-5/2-7 pp. 20-25; restrictions pp. 26-27; dedicated pins pp. 29-30.
Scope is NRW16X/NRW32X, not an assumed older P4 package. F1 is `G` on 0-54.
Below, `SPI2_*` and `GMAC_*` abbreviate the corresponding `*_PAD` names.

| GPIO | Direct alternatives | Analog / restriction |
| --- | --- | --- |
| 0-1 | F0=GPIO | XTAL32K N/P; LP0/1 |
| 2-5 | F0=MTCK,MTDI,MTMS,MTDO | TOUCH1-4; LP2-5 |
| 6-7 | F3=SPI2_HOLD/CS | TOUCH5/6; LP6/7 |
| 8-9 | F2=UART0 RTS/CTS; F3=SPI2_D/CK | TOUCH7/8; LP8/9 |
| 10-11 | F2=UART1 TX/RX; F3=SPI2_Q/WP | TOUCH9/10; LP10/11 |
| 12-13 | F2=UART1 RTS/CTS | TOUCH11/12; LP12/13 |
| 14-15 | GPIO | TOUCH13/14; LP14/15; LP UART TX/RX |
| 16-23 | GPIO; GPIO23 F3=REF_50M_CLK | ADC1_CH0-7 |
| 24-25 | GPIO | USB PHY N0/P0; Serial/JTAG default |
| 26-27 | GPIO | USB PHY N1/P1 |
| 28-31 | F2=SPI2_CS,D,CK,Q; F3=GMAC_RXDV,RXD0,RXD1,RXER | — |
| 32-33 | F2=SPI2_HOLD/WP; F3=GMAC_RMII_CLK/TXEN | — |
| 34-36 | F2=SPI2_IO4-6; F3=GMAC_TXD0,TXD1,TXER | Straps |
| 37-38 | F0=UART0 TX/RX; F2=SPI2_IO7/DQS | Straps |
| 39 | F0=SD1_DATA0; F3=REF_50M_CLK | — |
| 40-42 | F0=SD1_DATA1-3; F3=GMAC_TXEN,TXD0,TXD1 | — |
| 43-44 | F0=SD1_CLK/CMD; F3=GMAC_TXER/RMII_CLK | — |
| 45-48 | F0=SD1_DATA4-7; F3=GMAC_RXDV,RXD0,RXD1,RXER | — |
| 49-50 | F3=GMAC_TXEN/RMII_CLK | ADC2_CH0/1 |
| 51-54 | F3=GMAC_RXDV,RXD0,RXD1,RXER | ADC2_CH2-5; comparators on 51-54 |

Flash, MIPI CSI/DSI and high-speed USB have dedicated package pins; these are not
spare GPIOs. Power domains and IO voltages must be taken from this package's
power table. LP UART uses LP mux F0 on 14/15, LP GPIO uses F1 there.

## What the current QEMU code implements

Source audit: `5e13098bde` (documentation-only successor of the frozen PCF build
source). This is a source inventory, not new runtime acceptance.

| Machine | Current external pin routing implementation | Limit for future modules |
| --- | --- | --- |
| esp8266 | Separate GPIO/IO_MUX model; mux-change GPIO notifications | No ESP32 matrix; validate each alternate route separately |
| esp32 | Opt-in modular GPIO Matrix plus selected native HSPI/VSPI routes | Incomplete silicon pin/power/analog restrictions |
| esp32c2 | C3-layout matrix path used by experimental machine | Numeric range21 does not prove fourteen package pins |
| esp32c3 | Opt-in matrix plus selected FSPI native routes | No complete electrical/analog/memory ownership model |
| esp32s3 | Separate type inherits ESP32 GPIO implementation | Full S3 mux/table routing not established |
| esp32c5 | GPIO register-offset specialization | Full C5 mux/table routing not established |
| esp32c6 | GPIO register-offset specialization | Package-specific mux routing not established |
| esp32c61 | GPIO register-offset specialization | Full C61 mux/table routing not established |
| esp32h2 | GPIO register-offset specialization | Package-specific mux routing not established |
| esp32h4 | GPIO register-offset specialization | H4 direct mux/package map not established |
| esp32p4 | GPIO register-offset specialization | Full P4 mux/LP/dedicated-pin routing not established |

Relevant sources: [shared GPIO](../hw/gpio/esp32_gpio.c),
[SPI/I2C sockets](../hw/ssi/esp_module.c),
[ESP8266 GPIO](../hw/gpio/esp8266_gpio.c),
[ESP8266 IO_MUX](../hw/misc/esp8266_iomux.c), and each machine's GPIO type in
`hw/gpio/esp32*_gpio.c`. The current socket range check is not a complete
package/capability validator. SSI fan-out is not a serial shift-register chain.

## Rules for subsequent external modules

Use this reference when defining the concrete wiring/profile contract. Select
chip/revision/package first; check exposed pad, direction, direct mux or actual
matrix signal, memory/USB/debug/strap reservations and relevant power domain.
Keep board reservations separate from silicon capability. Diagnose unsupported
model routes explicitly; accepting a property does not establish emulation.

Physical connections and external device state persist across firmware mux
changes. Decode IO_MUX, matrix input selection, output enable/source/inversion,
open drain, input enable, hold and sleep state in the SoC model. A pin may drive
a peripheral output while its enabled input is sampled separately; do not model
all pin functions as a single mutually exclusive enum. Straps are sampled at
the documented reset stage, not continuously throughout ordinary GPIO use.

The [ESP32 TRM v5.9, chapter 6, pp. 114-120](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=114)
and [ESP32-C3 TRM v1.4, chapter 5, pp. 159-167](https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf#page=159)
describe matrix versus direct routing. In particular, a C3 input can feed several
peripherals and one peripheral output can feed several pins; output-enable
ownership, inversion and input enables matter in addition to function selection.

Keep the existing direct/bulk protocol callbacks. Add an event-driven bit-bang
path only for the delivered device's actual edge semantics, sharing its same
shift/transaction/latch state. Switching GPIO/SPI during a partial transfer must
neither reset the device nor consume a clock twice. No polling thread, DLL
reload, per-access table scan or new general dispatch layer is required by this
reference. Validate static wiring at startup and refresh affected routing when
guest configuration changes. Shared implementation changes still require their
concrete contract review and affected ESP32/C3/S3 regressions.
