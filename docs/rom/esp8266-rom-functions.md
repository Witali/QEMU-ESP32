# ESP8266 ROM symbol and address index

Complete official NONOS symbol table, including seven non-ROM absolute symbols.
Types are unavailable. Name-derived descriptions are navigation aids, not reviewed behavior.
See [provenance and limits](../ESP8266_ROM.md) and [full listing](esp8266-rom.annotated.txt).

| Address | Symbol | Purpose / confidence |
| --- | --- | --- |
| `0x3fffc714` | `flashchip` | runtime/library helper or named data: flashchip; body not reviewed (name-derived only) |
| `0x3fffccf0` | `Te0` | runtime/library helper or named data: Te0; body not reviewed (name-derived only) |
| `0x3fffd0f0` | `rcons` | runtime/library helper or named data: rcons; body not reviewed (name-derived only) |
| `0x3fffd100` | `Td0` | runtime/library helper or named data: Td0; body not reviewed (name-derived only) |
| `0x3fffd500` | `Td4s` | runtime/library helper or named data: Td4s; body not reviewed (name-derived only) |
| `0x3fffde10` | `UartDev` | UART, loader/message or memory helper: UartDev; body not reviewed (name-derived only) |
| `0x40000010` | `_DebugExceptionVector` | architecture/compiler/runtime helper or absolute linker symbol:  DebugExceptionVector; body not reviewed (name-derived only) |
| `0x40000020` | `_NMIExceptionVector` | architecture/compiler/runtime helper or absolute linker symbol:  NMIExceptionVector; body not reviewed (name-derived only) |
| `0x40000030` | `_KernelExceptionVector` | architecture/compiler/runtime helper or absolute linker symbol:  KernelExceptionVector; body not reviewed (name-derived only) |
| `0x40000050` | `_UserExceptionVector` | architecture/compiler/runtime helper or absolute linker symbol:  UserExceptionVector; body not reviewed (name-derived only) |
| `0x40000070` | `_DoubleExceptionVector` | architecture/compiler/runtime helper or absolute linker symbol:  DoubleExceptionVector; body not reviewed (name-derived only) |
| `0x40000080` | `_ResetVector` | Reset entry; transfers control to _ResetHandler. (reviewed access subset) |
| `0x400000a4` | `_ResetHandler` | Initializes LX106 processor state before ROM startup. (reviewed access subset) |
| `0x4000042c` | `_start` | architecture/compiler/runtime helper or absolute linker symbol:  start; body not reviewed (name-derived only) |
| `0x40000454` | `_xtos_set_exception_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set exception handler; body not reviewed (name-derived only) |
| `0x4000048c` | `_xtos_l1int_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos l1int handler; body not reviewed (name-derived only) |
| `0x4000056c` | `_xtos_restore_intlevel` | architecture/compiler/runtime helper or absolute linker symbol:  xtos restore intlevel; body not reviewed (name-derived only) |
| `0x40000574` | `_xtos_set_vpri` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set vpri; body not reviewed (name-derived only) |
| `0x40000590` | `_xtos_cause3_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos cause3 handler; body not reviewed (name-derived only) |
| `0x40000598` | `_xtos_c_wrapper_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos c wrapper handler; body not reviewed (name-derived only) |
| `0x400005f0` | `srand` | runtime/library helper or named data: srand; body not reviewed (name-derived only) |
| `0x40000600` | `rand` | runtime/library helper or named data: rand; body not reviewed (name-derived only) |
| `0x40000650` | `__muldi3` | architecture/compiler/runtime helper or absolute linker symbol:   muldi3; body not reviewed (name-derived only) |
| `0x40000688` | `xthal_bcopy` | architecture/compiler/runtime helper or absolute linker symbol: xthal bcopy; body not reviewed (name-derived only) |
| `0x400006c4` | `xthal_memcpy` | architecture/compiler/runtime helper or absolute linker symbol: xthal memcpy; body not reviewed (name-derived only) |
| `0x4000074c` | `xthal_copy123` | architecture/compiler/runtime helper or absolute linker symbol: xthal copy123; body not reviewed (name-derived only) |
| `0x40000814` | `cmd_parse` | runtime/library helper or named data: cmd parse; body not reviewed (name-derived only) |
| `0x4000091c` | `get_first_seg` | runtime/library helper or named data: get first seg; body not reviewed (name-derived only) |
| `0x40000a04` | `remove_head_space` | runtime/library helper or named data: remove head space; body not reviewed (name-derived only) |
| `0x40000a60` | `convert_para_str` | runtime/library helper or named data: convert para str; body not reviewed (name-derived only) |
| `0x40000b24` | `conv_str_decimal` | runtime/library helper or named data: conv str decimal; body not reviewed (name-derived only) |
| `0x40000cb8` | `conv_str_hex` | runtime/library helper or named data: conv str hex; body not reviewed (name-derived only) |
| `0x40000dc0` | `ets_set_idle_cb` | ROM event/timer/console, RTC or sleep helper: ets set idle cb; body not reviewed (name-derived only) |
| `0x40000dd0` | `ets_task` | ROM event/timer/console, RTC or sleep helper: ets task; body not reviewed (name-derived only) |
| `0x40000e04` | `ets_run` | ROM event/timer/console, RTC or sleep helper: ets run; body not reviewed (name-derived only) |
| `0x40000e24` | `ets_post` | ROM event/timer/console, RTC or sleep helper: ets post; body not reviewed (name-derived only) |
| `0x40000f74` | `ets_intr_lock` | ROM event/timer/console, RTC or sleep helper: ets intr lock; body not reviewed (name-derived only) |
| `0x40000f80` | `ets_intr_unlock` | ROM event/timer/console, RTC or sleep helper: ets intr unlock; body not reviewed (name-derived only) |
| `0x40000f88` | `ets_isr_attach` | ROM event/timer/console, RTC or sleep helper: ets isr attach; body not reviewed (name-derived only) |
| `0x40000f98` | `ets_isr_mask` | ROM event/timer/console, RTC or sleep helper: ets isr mask; body not reviewed (name-derived only) |
| `0x40000fa8` | `ets_isr_unmask` | ROM event/timer/console, RTC or sleep helper: ets isr unmask; body not reviewed (name-derived only) |
| `0x40000fbc` | `ets_set_user_start` | ROM event/timer/console, RTC or sleep helper: ets set user start; body not reviewed (name-derived only) |
| `0x40000fec` | `main` | runtime/library helper or named data: main; body not reviewed (name-derived only) |
| `0x400018a4` | `ets_memset` | Fill memory with a repeated byte value; body not reviewed (name-derived only) |
| `0x400018b4` | `ets_memcpy` | Copy the requested number of memory bytes; body not reviewed (name-derived only) |
| `0x400018c4` | `ets_memmove` | Copy memory bytes allowing overlap; body not reviewed (name-derived only) |
| `0x400018d4` | `ets_memcmp` | Compare two byte ranges; body not reviewed (name-derived only) |
| `0x40001998` | `mem_init` | runtime/library helper or named data: mem init; body not reviewed (name-derived only) |
| `0x400019e0` | `mem_free` | runtime/library helper or named data: mem free; body not reviewed (name-derived only) |
| `0x40001a14` | `mem_trim` | runtime/library helper or named data: mem trim; body not reviewed (name-derived only) |
| `0x40001b40` | `mem_malloc` | runtime/library helper or named data: mem malloc; body not reviewed (name-derived only) |
| `0x40001c2c` | `mem_calloc` | runtime/library helper or named data: mem calloc; body not reviewed (name-derived only) |
| `0x40001c58` | `mem_zalloc` | runtime/library helper or named data: mem zalloc; body not reviewed (name-derived only) |
| `0x40001c6c` | `mem_realloc` | runtime/library helper or named data: mem realloc; body not reviewed (name-derived only) |
| `0x40001cb8` | `eprintf_init_buf` | runtime/library helper or named data: eprintf init buf; body not reviewed (name-derived only) |
| `0x40001d14` | `eprintf` | runtime/library helper or named data: eprintf; body not reviewed (name-derived only) |
| `0x40001d48` | `eprintf_to_host` | runtime/library helper or named data: eprintf to host; body not reviewed (name-derived only) |
| `0x40001da0` | `ets_write_char` | ROM event/timer/console, RTC or sleep helper: ets write char; body not reviewed (name-derived only) |
| `0x40001f00` | `ets_vprintf` | Format console output using a variadic argument list; body not reviewed (name-derived only) |
| `0x4000242c` | `ets_install_putc1` | ROM event/timer/console, RTC or sleep helper: ets install putc1; body not reviewed (name-derived only) |
| `0x40002438` | `ets_install_uart_printf` | ROM event/timer/console, RTC or sleep helper: ets install uart printf; body not reviewed (name-derived only) |
| `0x40002450` | `ets_install_external_printf` | ROM event/timer/console, RTC or sleep helper: ets install external printf; body not reviewed (name-derived only) |
| `0x4000248c` | `ets_install_putc2` | ROM event/timer/console, RTC or sleep helper: ets install putc2; body not reviewed (name-derived only) |
| `0x40002494` | `est_get_printf_buf_remain_len` | runtime/library helper or named data: est get printf buf remain len; body not reviewed (name-derived only) |
| `0x4000249c` | `est_reset_printf_buf_len` | runtime/library helper or named data: est reset printf buf len; body not reviewed (name-derived only) |
| `0x400024cc` | `ets_printf` | Format and emit console output; body not reviewed (name-derived only) |
| `0x40002544` | `ets_uart_printf` | ROM event/timer/console, RTC or sleep helper: ets uart printf; body not reviewed (name-derived only) |
| `0x40002578` | `ets_external_printf` | ROM event/timer/console, RTC or sleep helper: ets external printf; body not reviewed (name-derived only) |
| `0x400025e0` | `rtc_get_reset_reason` | Reads RTC reset/wakeup state and the control bit21 latch. (reviewed access subset) |
| `0x4000264c` | `software_reset` | runtime/library helper or named data: software reset; body not reviewed (name-derived only) |
| `0x40002668` | `rtc_set_sleep_mode` | Reads RTC counter, programs wake alarm/control; full power/sleep is unimplemented. (reviewed access subset) |
| `0x4000269c` | `dtm_params_init` | ROM event/timer/console, RTC or sleep helper: dtm params init; body not reviewed (name-derived only) |
| `0x400026c8` | `dtm_set_intr_mask` | ROM event/timer/console, RTC or sleep helper: dtm set intr mask; body not reviewed (name-derived only) |
| `0x400026d0` | `dtm_get_intr_mask` | ROM event/timer/console, RTC or sleep helper: dtm get intr mask; body not reviewed (name-derived only) |
| `0x400026dc` | `dtm_set_params` | ROM event/timer/console, RTC or sleep helper: dtm set params; body not reviewed (name-derived only) |
| `0x400027a4` | `save_rxbcn_mactime` | runtime/library helper or named data: save rxbcn mactime; body not reviewed (name-derived only) |
| `0x400027ac` | `save_tsf_us` | runtime/library helper or named data: save tsf us; body not reviewed (name-derived only) |
| `0x400027b8` | `ets_enter_sleep` | ROM event/timer/console, RTC or sleep helper: ets enter sleep; body not reviewed (name-derived only) |
| `0x40002870` | `rtc_enter_sleep` | Entry path writes zero to RTC 0x60000710 before later sleep setup; physical bit effects unverified. (reviewed access subset) |
| `0x400029ec` | `rtc_intr_handler` | Reads RTC causes at 0x60000728, W1C at 0x60000724, disables at 0x60000720. (reviewed access subset) |
| `0x40002a40` | `ets_rtc_int_register` | Disables RTC enables 0..2, installs ISR3, clears causes, unmasks CPU IRQ3. (reviewed access subset) |
| `0x40002a88` | `ets_strcpy` | Copy a zero-terminated string; body not reviewed (name-derived only) |
| `0x40002a98` | `ets_strncpy` | Copy/pad a bounded string range; body not reviewed (name-derived only) |
| `0x40002aa8` | `ets_strcmp` | Compare two zero-terminated strings; body not reviewed (name-derived only) |
| `0x40002ab8` | `ets_strncmp` | Compare up to a bounded number of string bytes; body not reviewed (name-derived only) |
| `0x40002ac8` | `ets_strlen` | Return zero-terminated string length; body not reviewed (name-derived only) |
| `0x40002ad8` | `ets_strstr` | Locate a substring; body not reviewed (name-derived only) |
| `0x40002ae8` | `ets_bzero` | Zero a memory range; body not reviewed (name-derived only) |
| `0x40002af8` | `ets_str2macaddr` | ROM event/timer/console, RTC or sleep helper: ets str2macaddr; body not reviewed (name-derived only) |
| `0x40002b74` | `ets_char2xdigit` | ROM event/timer/console, RTC or sleep helper: ets char2xdigit; body not reviewed (name-derived only) |
| `0x40002bcc` | `ets_getc` | ROM event/timer/console, RTC or sleep helper: ets getc; body not reviewed (name-derived only) |
| `0x40002be8` | `ets_putc` | ROM event/timer/console, RTC or sleep helper: ets putc; body not reviewed (name-derived only) |
| `0x40002c48` | `ets_timer_setfn` | ROM event/timer/console, RTC or sleep helper: ets timer setfn; body not reviewed (name-derived only) |
| `0x40002c64` | `timer_insert` | runtime/library helper or named data: timer insert; body not reviewed (name-derived only) |
| `0x40002cc4` | `ets_timer_arm` | ROM event/timer/console, RTC or sleep helper: ets timer arm; body not reviewed (name-derived only) |
| `0x40002d40` | `ets_timer_disarm` | ROM event/timer/console, RTC or sleep helper: ets timer disarm; body not reviewed (name-derived only) |
| `0x40002d80` | `ets_timer_done` | ROM event/timer/console, RTC or sleep helper: ets timer done; body not reviewed (name-derived only) |
| `0x40002da8` | `ets_timer_handler_isr` | ROM event/timer/console, RTC or sleep helper: ets timer handler isr; body not reviewed (name-derived only) |
| `0x40002e68` | `ets_timer_init` | ROM event/timer/console, RTC or sleep helper: ets timer init; body not reviewed (name-derived only) |
| `0x40002ecc` | `ets_delay_us` | ROM event/timer/console, RTC or sleep helper: ets delay us; body not reviewed (name-derived only) |
| `0x40002f04` | `ets_update_cpu_frequency` | ROM event/timer/console, RTC or sleep helper: ets update cpu frequency; body not reviewed (name-derived only) |
| `0x40002f0c` | `ets_get_cpu_frequency` | ROM event/timer/console, RTC or sleep helper: ets get cpu frequency; body not reviewed (name-derived only) |
| `0x40002f34` | `ets_wdt_get_mode` | ROM event/timer/console, RTC or sleep helper: ets wdt get mode; body not reviewed (name-derived only) |
| `0x40002fa0` | `ets_wdt_enable` | ROM event/timer/console, RTC or sleep helper: ets wdt enable; body not reviewed (name-derived only) |
| `0x400030f0` | `ets_wdt_disable` | ROM event/timer/console, RTC or sleep helper: ets wdt disable; body not reviewed (name-derived only) |
| `0x40003158` | `ets_wdt_restore` | ROM event/timer/console, RTC or sleep helper: ets wdt restore; body not reviewed (name-derived only) |
| `0x40003170` | `ets_wdt_init` | ROM event/timer/console, RTC or sleep helper: ets wdt init; body not reviewed (name-derived only) |
| `0x400031b4` | `roundup2` | runtime/library helper or named data: roundup2; body not reviewed (name-derived only) |
| `0x400031c0` | `multofup` | runtime/library helper or named data: multofup; body not reviewed (name-derived only) |
| `0x40003230` | `UartConnCheck` | UART, loader/message or memory helper: UartConnCheck; body not reviewed (name-derived only) |
| `0x40003368` | `UartDwnLdProc` | UART, loader/message or memory helper: UartDwnLdProc; body not reviewed (name-derived only) |
| `0x40003538` | `FlashDwnLdStartMsgProc` | runtime/library helper or named data: FlashDwnLdStartMsgProc; body not reviewed (name-derived only) |
| `0x400035a0` | `FilePacketSendReqMsgProc` | UART, loader/message or memory helper: FilePacketSendReqMsgProc; body not reviewed (name-derived only) |
| `0x40003658` | `FlashDwnLdStopReqMsgProc` | runtime/library helper or named data: FlashDwnLdStopReqMsgProc; body not reviewed (name-derived only) |
| `0x4000368c` | `FlashDwnLdParamCfgMsgProc` | runtime/library helper or named data: FlashDwnLdParamCfgMsgProc; body not reviewed (name-derived only) |
| `0x400036c4` | `MemDwnLdStartMsgProc` | UART, loader/message or memory helper: MemDwnLdStartMsgProc; body not reviewed (name-derived only) |
| `0x400036f0` | `MemPacketSendReqMsgProc` | UART, loader/message or memory helper: MemPacketSendReqMsgProc; body not reviewed (name-derived only) |
| `0x4000377c` | `MemDwnLdStopReqMsgProc` | UART, loader/message or memory helper: MemDwnLdStopReqMsgProc; body not reviewed (name-derived only) |
| `0x400037a0` | `UartConnectProc` | UART, loader/message or memory helper: UartConnectProc; body not reviewed (name-derived only) |
| `0x400037ac` | `UartRegWriteProc` | UART, loader/message or memory helper: UartRegWriteProc; body not reviewed (name-derived only) |
| `0x4000381c` | `UartRegReadProc` | UART, loader/message or memory helper: UartRegReadProc; body not reviewed (name-derived only) |
| `0x4000383c` | `uartAttach` | UART, loader/message or memory helper: uartAttach; body not reviewed (name-derived only) |
| `0x400038a4` | `uart_buff_switch` | UART, loader/message or memory helper: uart buff switch; body not reviewed (name-derived only) |
| `0x40003924` | `uart_baudrate_detect` | UART, loader/message or memory helper: uart baudrate detect; body not reviewed (name-derived only) |
| `0x40003a14` | `Uart_Init` | UART, loader/message or memory helper: Uart Init; body not reviewed (name-derived only) |
| `0x40003b30` | `uart_tx_one_char` | UART, loader/message or memory helper: uart tx one char; body not reviewed (name-derived only) |
| `0x40003b64` | `uart_rx_one_char_block` | UART, loader/message or memory helper: uart rx one char block; body not reviewed (name-derived only) |
| `0x40003b8c` | `uart_rx_one_char` | UART, loader/message or memory helper: uart rx one char; body not reviewed (name-derived only) |
| `0x40003bbc` | `uart_rx_intr_handler` | UART, loader/message or memory helper: uart rx intr handler; body not reviewed (name-derived only) |
| `0x40003c30` | `UartRxString` | UART, loader/message or memory helper: UartRxString; body not reviewed (name-derived only) |
| `0x40003c80` | `send_packet` | runtime/library helper or named data: send packet; body not reviewed (name-derived only) |
| `0x40003cf4` | `SendMsg` | UART, loader/message or memory helper: SendMsg; body not reviewed (name-derived only) |
| `0x40003d08` | `recv_packet` | runtime/library helper or named data: recv packet; body not reviewed (name-derived only) |
| `0x40003eac` | `RcvMsg` | UART, loader/message or memory helper: RcvMsg; body not reviewed (name-derived only) |
| `0x40003ec8` | `uart_rx_readbuff` | UART, loader/message or memory helper: uart rx readbuff; body not reviewed (name-derived only) |
| `0x40003ef4` | `UartGetCmdLn` | UART, loader/message or memory helper: UartGetCmdLn; body not reviewed (name-derived only) |
| `0x40003f4c` | `GetUartDevice` | runtime/library helper or named data: GetUartDevice; body not reviewed (name-derived only) |
| `0x40003f58` | `SelectSpiFunction` | Selects flash pin functions; reaches the unresolved SAR zero write. (reviewed access subset) |
| `0x400043c8` | `SPI_read_status` | Starts dedicated flash status-read command and retrieves the result. (reviewed access subset) |
| `0x40004400` | `SPI_write_status` | Loads SPI RD_STATUS and starts dedicated flash status-write command. (reviewed access subset) |
| `0x4000443c` | `SPI_write_enable` | SPI flash helper: SPI write enable; body not reviewed (name-derived only) |
| `0x4000448c` | `Wait_SPI_Idle` | SPI flash helper: Wait SPI Idle; body not reviewed (name-derived only) |
| `0x400044c0` | `Enable_QMode` | Sets SPI CTRL.bit22 and requests two-byte WRSR value 0x0200 (SR2.QE). (reviewed access subset) |
| `0x40004644` | `spi_flash_attach` | SPI flash helper: spi flash attach; body not reviewed (name-derived only) |
| `0x40004678` | `Cache_Read_Enable` | Configures flash mapping/cache allocation; see ESP8266 cache tests. (reviewed access subset) |
| `0x400047f0` | `Cache_Read_Disable` | Disables the flash instruction mapping/cache access. (reviewed access subset) |
| `0x40004878` | `SPIUnlock` | SPI flash helper: SPIUnlock; body not reviewed (name-derived only) |
| `0x400048a8` | `SPILock` | SPI flash helper: SPILock; body not reviewed (name-derived only) |
| `0x400048ec` | `SPIReadModeCnfig` | SPI flash helper: SPIReadModeCnfig; body not reviewed (name-derived only) |
| `0x40004984` | `SPIEraseChip` | SPI flash helper: SPIEraseChip; body not reviewed (name-derived only) |
| `0x400049b4` | `SPIEraseBlock` | SPI flash helper: SPIEraseBlock; body not reviewed (name-derived only) |
| `0x40004a00` | `SPIEraseSector` | SPI flash helper: SPIEraseSector; body not reviewed (name-derived only) |
| `0x40004a4c` | `SPIWrite` | SPI flash helper: SPIWrite; body not reviewed (name-derived only) |
| `0x40004b1c` | `SPIRead` | Reads external flash into a caller buffer through the SPI frontend. (reviewed access subset) |
| `0x40004b44` | `SPIEraseArea` | SPI flash helper: SPIEraseArea; body not reviewed (name-derived only) |
| `0x40004c2c` | `SPIParamCfg` | SPI flash helper: SPIParamCfg; body not reviewed (name-derived only) |
| `0x40004c50` | `gpio_init` | runtime/library helper or named data: gpio init; body not reviewed (name-derived only) |
| `0x40004cd0` | `gpio_output_set` | runtime/library helper or named data: gpio output set; body not reviewed (name-derived only) |
| `0x40004cf0` | `gpio_input_get` | runtime/library helper or named data: gpio input get; body not reviewed (name-derived only) |
| `0x40004d04` | `gpio_register_set` | runtime/library helper or named data: gpio register set; body not reviewed (name-derived only) |
| `0x40004d5c` | `gpio_register_get` | runtime/library helper or named data: gpio register get; body not reviewed (name-derived only) |
| `0x40004d88` | `gpio_intr_pending` | runtime/library helper or named data: gpio intr pending; body not reviewed (name-derived only) |
| `0x40004d90` | `gpio_pin_intr_state_set` | runtime/library helper or named data: gpio pin intr state set; body not reviewed (name-derived only) |
| `0x40004dcc` | `gpio_intr_ack` | runtime/library helper or named data: gpio intr ack; body not reviewed (name-derived only) |
| `0x40004e28` | `gpio_intr_handler_register` | runtime/library helper or named data: gpio intr handler register; body not reviewed (name-derived only) |
| `0x40004e90` | `gpio_pin_wakeup_enable` | runtime/library helper or named data: gpio pin wakeup enable; body not reviewed (name-derived only) |
| `0x40004ed4` | `gpio_pin_wakeup_disable` | runtime/library helper or named data: gpio pin wakeup disable; body not reviewed (name-derived only) |
| `0x40004efc` | `gpio_intr_test` | runtime/library helper or named data: gpio intr test; body not reviewed (name-derived only) |
| `0x40004f40` | `lldesc_build_chain` | runtime/library helper or named data: lldesc build chain; body not reviewed (name-derived only) |
| `0x40005050` | `lldesc_num2link` | runtime/library helper or named data: lldesc num2link; body not reviewed (name-derived only) |
| `0x4000507c` | `lldesc_set_owner` | runtime/library helper or named data: lldesc set owner; body not reviewed (name-derived only) |
| `0x400050fc` | `sip_post` | runtime/library helper or named data: sip post; body not reviewed (name-derived only) |
| `0x40005180` | `sip_alloc_to_host_evt` | runtime/library helper or named data: sip alloc to host evt; body not reviewed (name-derived only) |
| `0x40005234` | `sip_to_host_evt_send_done` | runtime/library helper or named data: sip to host evt send done; body not reviewed (name-derived only) |
| `0x400052c0` | `sip_reclaim_tx_data_pkt` | runtime/library helper or named data: sip reclaim tx data pkt; body not reviewed (name-derived only) |
| `0x4000534c` | `sip_reclaim_from_host_cmd` | runtime/library helper or named data: sip reclaim from host cmd; body not reviewed (name-derived only) |
| `0x4000544c` | `sip_install_rx_ctrl_cb` | runtime/library helper or named data: sip install rx ctrl cb; body not reviewed (name-derived only) |
| `0x4000545c` | `sip_install_rx_data_cb` | runtime/library helper or named data: sip install rx data cb; body not reviewed (name-derived only) |
| `0x40005668` | `sip_get_state` | runtime/library helper or named data: sip get state; body not reviewed (name-derived only) |
| `0x4000567c` | `sip_init_attach` | runtime/library helper or named data: sip init attach; body not reviewed (name-derived only) |
| `0x400056c4` | `sip_post_init` | runtime/library helper or named data: sip post init; body not reviewed (name-derived only) |
| `0x40005808` | `sip_send` | runtime/library helper or named data: sip send; body not reviewed (name-derived only) |
| `0x40005864` | `sip_to_host_chain_append` | runtime/library helper or named data: sip to host chain append; body not reviewed (name-derived only) |
| `0x400058a8` | `sip_get_ptr` | runtime/library helper or named data: sip get ptr; body not reviewed (name-derived only) |
| `0x40005c1c` | `slc_reattach` | runtime/library helper or named data: slc reattach; body not reviewed (name-derived only) |
| `0x40005c50` | `slc_init_attach` | runtime/library helper or named data: slc init attach; body not reviewed (name-derived only) |
| `0x40005d90` | `slc_enable` | runtime/library helper or named data: slc enable; body not reviewed (name-derived only) |
| `0x40005db8` | `slc_select_tohost_gpio_mode` | runtime/library helper or named data: slc select tohost gpio mode; body not reviewed (name-derived only) |
| `0x40005dc0` | `slc_select_tohost_gpio` | runtime/library helper or named data: slc select tohost gpio; body not reviewed (name-derived only) |
| `0x40005de4` | `slc_send_to_host_chain` | runtime/library helper or named data: slc send to host chain; body not reviewed (name-derived only) |
| `0x40005e94` | `slc_from_host_chain_recycle` | runtime/library helper or named data: slc from host chain recycle; body not reviewed (name-derived only) |
| `0x40005f10` | `slc_to_host_chain_recycle` | runtime/library helper or named data: slc to host chain recycle; body not reviewed (name-derived only) |
| `0x40005f24` | `slc_from_host_chain_fetch` | runtime/library helper or named data: slc from host chain fetch; body not reviewed (name-derived only) |
| `0x40006014` | `slc_pause_from_host` | runtime/library helper or named data: slc pause from host; body not reviewed (name-derived only) |
| `0x4000603c` | `slc_resume_from_host` | runtime/library helper or named data: slc resume from host; body not reviewed (name-derived only) |
| `0x40006068` | `slc_set_host_io_max_window` | runtime/library helper or named data: slc set host io max window; body not reviewed (name-derived only) |
| `0x4000608c` | `slc_init_credit` | runtime/library helper or named data: slc init credit; body not reviewed (name-derived only) |
| `0x400060ac` | `slc_add_credits` | runtime/library helper or named data: slc add credits; body not reviewed (name-derived only) |
| `0x400060c0` | `rom_abs_temp` | runtime/library helper or named data: rom abs temp; body not reviewed (name-derived only) |
| `0x400060d0` | `rom_chip_v5_disable_cca` | runtime/library helper or named data: rom chip v5 disable cca; body not reviewed (name-derived only) |
| `0x400060ec` | `rom_chip_v5_enable_cca` | runtime/library helper or named data: rom chip v5 enable cca; body not reviewed (name-derived only) |
| `0x4000610c` | `rom_chip_v5_sense_backoff` | runtime/library helper or named data: rom chip v5 sense backoff; body not reviewed (name-derived only) |
| `0x4000615c` | `rom_dc_iq_est` | runtime/library helper or named data: rom dc iq est; body not reviewed (name-derived only) |
| `0x400061b8` | `rom_en_pwdet` | runtime/library helper or named data: rom en pwdet; body not reviewed (name-derived only) |
| `0x40006238` | `rom_get_bb_atten` | runtime/library helper or named data: rom get bb atten; body not reviewed (name-derived only) |
| `0x40006260` | `rom_get_corr_power` | runtime/library helper or named data: rom get corr power; body not reviewed (name-derived only) |
| `0x400062dc` | `rom_get_fm_sar_dout` | runtime/library helper or named data: rom get fm sar dout; body not reviewed (name-derived only) |
| `0x40006394` | `rom_get_noisefloor` | runtime/library helper or named data: rom get noisefloor; body not reviewed (name-derived only) |
| `0x400063b0` | `rom_get_power_db` | runtime/library helper or named data: rom get power db; body not reviewed (name-derived only) |
| `0x40006400` | `rom_iq_est_disable` | runtime/library helper or named data: rom iq est disable; body not reviewed (name-derived only) |
| `0x40006430` | `rom_iq_est_enable` | runtime/library helper or named data: rom iq est enable; body not reviewed (name-derived only) |
| `0x40006484` | `rom_linear_to_db` | runtime/library helper or named data: rom linear to db; body not reviewed (name-derived only) |
| `0x4000650c` | `rom_set_txclk_en` | runtime/library helper or named data: rom set txclk en; body not reviewed (name-derived only) |
| `0x40006550` | `rom_set_rxclk_en` | runtime/library helper or named data: rom set rxclk en; body not reviewed (name-derived only) |
| `0x400065a4` | `rom_mhz2ieee` | runtime/library helper or named data: rom mhz2ieee; body not reviewed (name-derived only) |
| `0x40006628` | `rom_rxiq_get_mis` | runtime/library helper or named data: rom rxiq get mis; body not reviewed (name-derived only) |
| `0x40006738` | `rom_sar_init` | Reads RTC 0x60000710 and ORs bit25 before later indirect calls; SAR clock/enable meaning is a hypothesis. (reviewed access subset) |
| `0x4000678c` | `rom_set_ana_inf_tx_scale` | runtime/library helper or named data: rom set ana inf tx scale; body not reviewed (name-derived only) |
| `0x400067c8` | `rom_set_loopback_gain` | runtime/library helper or named data: rom set loopback gain; body not reviewed (name-derived only) |
| `0x40006830` | `rom_set_noise_floor` | RMWs 0x60009b64 low9 bits and 0x60009b60 bits1/15/17; software sequence reviewed, physical noise-floor/calibration effects unqualified. (reviewed access subset) |
| `0x40006874` | `rom_start_noisefloor` | RMWs 0x60009b64 low12 bits and ORs 0x28002 into 0x60009b60; preserves that word's SDK-toggled bit0. No RF or completion behavior established. (reviewed access subset) |
| `0x400068b4` | `rom_start_tx_tone` | runtime/library helper or named data: rom start tx tone; body not reviewed (name-derived only) |
| `0x4000698c` | `rom_stop_tx_tone` | runtime/library helper or named data: rom stop tx tone; body not reviewed (name-derived only) |
| `0x40006a1c` | `rom_txtone_linear_pwr` | runtime/library helper or named data: rom txtone linear pwr; body not reviewed (name-derived only) |
| `0x40006a98` | `rom_tx_mac_disable` | runtime/library helper or named data: rom tx mac disable; body not reviewed (name-derived only) |
| `0x40006ad4` | `rom_tx_mac_enable` | runtime/library helper or named data: rom tx mac enable; body not reviewed (name-derived only) |
| `0x40006b08` | `phy_get_romfuncs` | internal analog/RF helper; no radio compatibility claim: phy get romfuncs; body not reviewed (name-derived only) |
| `0x40006b10` | `rom_ana_inf_gating_en` | runtime/library helper or named data: rom ana inf gating en; body not reviewed (name-derived only) |
| `0x40006c50` | `rom_set_channel_freq` | runtime/library helper or named data: rom set channel freq; body not reviewed (name-derived only) |
| `0x40006f84` | `rom_chip_50_set_channel` | runtime/library helper or named data: rom chip 50 set channel; body not reviewed (name-derived only) |
| `0x4000711c` | `rom_chip_v5_rx_init` | runtime/library helper or named data: rom chip v5 rx init; body not reviewed (name-derived only) |
| `0x4000718c` | `rom_chip_v5_tx_init` | runtime/library helper or named data: rom chip v5 tx init; body not reviewed (name-derived only) |
| `0x40007268` | `rom_i2c_readReg` | Writes block/register to 0x60000d00+4*host_id, polls bit25, returns data bits23:16. (reviewed access subset) |
| `0x4000729c` | `rom_i2c_readReg_Mask` | Calls table offset144, shifts by lsb and masks the inclusive field width. (reviewed access subset) |
| `0x400072d8` | `rom_i2c_writeReg` | Packs block/register/data and write bit24 at 0x60000d00+4*host_id, polls bit25. (reviewed access subset) |
| `0x4000730c` | `rom_i2c_writeReg_Mask` | Reads via table offset144, preserves other bits and writes via offset152. (reviewed access subset) |
| `0x4000737c` | `rom_pbus_debugmode` | Tests PBUS mode bit0 and MAC/PHY bit1, then sets companion 0x60009b08 bit27 and PBUS 0x60000594 bit0; RF handshaking is unqualified. (reviewed access subset) |
| `0x40007410` | `rom_pbus_enter_debugmode` | runtime/library helper or named data: rom pbus enter debugmode; body not reviewed (name-derived only) |
| `0x40007448` | `rom_pbus_exit_debugmode` | runtime/library helper or named data: rom pbus exit debugmode; body not reviewed (name-derived only) |
| `0x4000747c` | `rom_pbus_force_test` | Writes PBUS command 0x60000594, polls 0x600005a0 bit31 until clear, then clears command bit1; hardware timing/effects unverified. (reviewed access subset) |
| `0x400074d8` | `rom_pbus_rd` | Reads packed PBUS data starting at 0x600005a4; extracts a caller-selected nine-bit field. Not the 0x600005a0 status word. (reviewed access subset) |
| `0x4000754c` | `rom_pbus_set_rxgain` | runtime/library helper or named data: rom pbus set rxgain; body not reviewed (name-derived only) |
| `0x40007610` | `rom_pbus_set_txgain` | runtime/library helper or named data: rom pbus set txgain; body not reviewed (name-derived only) |
| `0x40007648` | `rom_pbus_workmode` | Clears PBUS 0x60000594 bit0 and companion 0x60009b08 bit27 before an indirect callback; radio/power effects are unqualified. (reviewed access subset) |
| `0x40007688` | `rom_pbus_xpd_rx_off` | runtime/library helper or named data: rom pbus xpd rx off; body not reviewed (name-derived only) |
| `0x400076cc` | `rom_pbus_xpd_rx_on` | runtime/library helper or named data: rom pbus xpd rx on; body not reviewed (name-derived only) |
| `0x400076fc` | `rom_pbus_xpd_tx_off` | runtime/library helper or named data: rom pbus xpd tx off; body not reviewed (name-derived only) |
| `0x40007740` | `rom_pbus_xpd_tx_on` | runtime/library helper or named data: rom pbus xpd tx on; body not reviewed (name-derived only) |
| `0x400077a0` | `rom_pbus_xpd_tx_on__low_gain` | runtime/library helper or named data: rom pbus xpd tx on  low gain; body not reviewed (name-derived only) |
| `0x40007804` | `rom_phy_reset_req` | Leaf RMW clears RTC 0x60000710 bits26..29 and preserves bit25; resulting hardware reset effects unverified. (reviewed access subset) |
| `0x4000781c` | `rom_restart_cal` | Reviewed software-only 75-byte body: three indirect block0x62/host1/register0 byte writes, 0x5f/0x7f/0x3f, through ROM PHY table +152. Hardware trigger/ready/reset/latency meaning remains unqualified. |
| `0x40007868` | `rom_rfpll_reset` | Reviewed five indirect byte writes through PHY table +152, including block `0x63`/host0/register1=`0xf3`; physical reset/readback/clock semantics remain unqualified. See [sequence](../ESP8266_RFPLL_RESET_SEQUENCE.md). |
| `0x400078dc` | `rom_write_rfpll_sdm` | runtime/library helper or named data: rom write rfpll sdm; body not reviewed (name-derived only) |
| `0x40007968` | `rom_rfpll_set_freq` | runtime/library helper or named data: rom rfpll set freq; body not reviewed (name-derived only) |
| `0x40007a28` | `rom_cal_tos_v50` | runtime/library helper or named data: rom cal tos v50; body not reviewed (name-derived only) |
| `0x40007bf0` | `rom_pbus_dco___SA2` | runtime/library helper or named data: rom pbus dco   SA2; body not reviewed (name-derived only) |
| `0x40007eb4` | `rom_rfcal_pwrctrl` | runtime/library helper or named data: rom rfcal pwrctrl; body not reviewed (name-derived only) |
| `0x4000804c` | `rom_rfcal_rxiq` | runtime/library helper or named data: rom rfcal rxiq; body not reviewed (name-derived only) |
| `0x40008264` | `rom_rfcal_rxiq_set_reg` | runtime/library helper or named data: rom rfcal rxiq set reg; body not reviewed (name-derived only) |
| `0x40008388` | `rom_rfcal_txcap` | runtime/library helper or named data: rom rfcal txcap; body not reviewed (name-derived only) |
| `0x40008610` | `rom_rfcal_txiq` | runtime/library helper or named data: rom rfcal txiq; body not reviewed (name-derived only) |
| `0x400088b8` | `rom_rfcal_txiq_cover` | runtime/library helper or named data: rom rfcal txiq cover; body not reviewed (name-derived only) |
| `0x40008a70` | `rom_rfcal_txiq_set_reg` | runtime/library helper or named data: rom rfcal txiq set reg; body not reviewed (name-derived only) |
| `0x40008b6c` | `rom_rxiq_cover_mg_mp` | runtime/library helper or named data: rom rxiq cover mg mp; body not reviewed (name-derived only) |
| `0x40008c6c` | `rom_set_txbb_atten` | runtime/library helper or named data: rom set txbb atten; body not reviewed (name-derived only) |
| `0x40008d34` | `rom_set_txiq_cal` | runtime/library helper or named data: rom set txiq cal; body not reviewed (name-derived only) |
| `0x40008dd0` | `rijndaelKeySetupDec` | runtime/library helper or named data: rijndaelKeySetupDec; body not reviewed (name-derived only) |
| `0x40008ea4` | `aes_decrypt_init` | runtime/library helper or named data: aes decrypt init; body not reviewed (name-derived only) |
| `0x400092d4` | `aes_decrypt` | runtime/library helper or named data: aes decrypt; body not reviewed (name-derived only) |
| `0x400092e4` | `aes_decrypt_deinit` | runtime/library helper or named data: aes decrypt deinit; body not reviewed (name-derived only) |
| `0x40009300` | `rijndaelKeySetupEnc` | runtime/library helper or named data: rijndaelKeySetupEnc; body not reviewed (name-derived only) |
| `0x40009410` | `aes_unwrap` | runtime/library helper or named data: aes unwrap; body not reviewed (name-derived only) |
| `0x400094fc` | `base64_encode` | runtime/library helper or named data: base64 encode; body not reviewed (name-derived only) |
| `0x40009648` | `base64_decode` | runtime/library helper or named data: base64 decode; body not reviewed (name-derived only) |
| `0x400097ac` | `md5_vector` | runtime/library helper or named data: md5 vector; body not reviewed (name-derived only) |
| `0x40009818` | `MD5Init` | runtime/library helper or named data: MD5Init; body not reviewed (name-derived only) |
| `0x40009834` | `MD5Update` | runtime/library helper or named data: MD5Update; body not reviewed (name-derived only) |
| `0x40009900` | `MD5Final` | runtime/library helper or named data: MD5Final; body not reviewed (name-derived only) |
| `0x4000a160` | `hmac_md5_vector` | runtime/library helper or named data: hmac md5 vector; body not reviewed (name-derived only) |
| `0x4000a2cc` | `hmac_md5` | runtime/library helper or named data: hmac md5; body not reviewed (name-derived only) |
| `0x4000a2ec` | `sha1_vector` | runtime/library helper or named data: sha1 vector; body not reviewed (name-derived only) |
| `0x4000a364` | `SHA1Transform` | runtime/library helper or named data: SHA1Transform; body not reviewed (name-derived only) |
| `0x4000b584` | `SHA1Init` | runtime/library helper or named data: SHA1Init; body not reviewed (name-derived only) |
| `0x4000b5a8` | `SHA1Update` | runtime/library helper or named data: SHA1Update; body not reviewed (name-derived only) |
| `0x4000b648` | `SHA1Final` | runtime/library helper or named data: SHA1Final; body not reviewed (name-derived only) |
| `0x4000b840` | `pbkdf2_sha1` | runtime/library helper or named data: pbkdf2 sha1; body not reviewed (name-derived only) |
| `0x4000b8b4` | `hmac_sha1_vector` | runtime/library helper or named data: hmac sha1 vector; body not reviewed (name-derived only) |
| `0x4000ba28` | `hmac_sha1` | runtime/library helper or named data: hmac sha1; body not reviewed (name-derived only) |
| `0x4000ba48` | `sha1_prf` | runtime/library helper or named data: sha1 prf; body not reviewed (name-derived only) |
| `0x4000bb3c` | `wepkey_64` | runtime/library helper or named data: wepkey 64; body not reviewed (name-derived only) |
| `0x4000bc40` | `wepkey_128` | runtime/library helper or named data: wepkey 128; body not reviewed (name-derived only) |
| `0x4000bd28` | `_xtos_set_interrupt_handler_arg` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set interrupt handler arg; body not reviewed (name-derived only) |
| `0x4000bd70` | `_xtos_set_interrupt_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set interrupt handler; body not reviewed (name-derived only) |
| `0x4000bd84` | `_xtos_ints_on` | architecture/compiler/runtime helper or absolute linker symbol:  xtos ints on; body not reviewed (name-derived only) |
| `0x4000bda4` | `_xtos_ints_off` | architecture/compiler/runtime helper or absolute linker symbol:  xtos ints off; body not reviewed (name-derived only) |
| `0x4000bdc8` | `strcmp` | Compare two zero-terminated strings; body not reviewed (name-derived only) |
| `0x4000bec8` | `strcpy` | Copy a zero-terminated string; body not reviewed (name-derived only) |
| `0x4000bf4c` | `strlen` | Return zero-terminated string length; body not reviewed (name-derived only) |
| `0x4000bfa8` | `strncmp` | Compare up to a bounded number of string bytes; body not reviewed (name-derived only) |
| `0x4000c0a0` | `strncpy` | Copy/pad a bounded string range; body not reviewed (name-derived only) |
| `0x4000c180` | `__addsf3` | architecture/compiler/runtime helper or absolute linker symbol:   addsf3; body not reviewed (name-derived only) |
| `0x4000c268` | `__subsf3` | architecture/compiler/runtime helper or absolute linker symbol:   subsf3; body not reviewed (name-derived only) |
| `0x4000c3dc` | `__mulsf3` | architecture/compiler/runtime helper or absolute linker symbol:   mulsf3; body not reviewed (name-derived only) |
| `0x4000c4c4` | `__fixunssfsi` | architecture/compiler/runtime helper or absolute linker symbol:   fixunssfsi; body not reviewed (name-derived only) |
| `0x4000c538` | `__adddf3` | architecture/compiler/runtime helper or absolute linker symbol:   adddf3; body not reviewed (name-derived only) |
| `0x4000c688` | `__subdf3` | architecture/compiler/runtime helper or absolute linker symbol:   subdf3; body not reviewed (name-derived only) |
| `0x4000c8f0` | `__muldf3` | architecture/compiler/runtime helper or absolute linker symbol:   muldf3; body not reviewed (name-derived only) |
| `0x4000cb94` | `__divdf3` | architecture/compiler/runtime helper or absolute linker symbol:   divdf3; body not reviewed (name-derived only) |
| `0x4000ccb8` | `__fixdfsi` | architecture/compiler/runtime helper or absolute linker symbol:   fixdfsi; body not reviewed (name-derived only) |
| `0x4000cd00` | `__fixunsdfsi` | architecture/compiler/runtime helper or absolute linker symbol:   fixunsdfsi; body not reviewed (name-derived only) |
| `0x4000cd5c` | `__truncdfsf2` | architecture/compiler/runtime helper or absolute linker symbol:   truncdfsf2; body not reviewed (name-derived only) |
| `0x4000cdfc` | `__extendsfdf2` | architecture/compiler/runtime helper or absolute linker symbol:   extendsfdf2; body not reviewed (name-derived only) |
| `0x4000ce60` | `__divdi3` | architecture/compiler/runtime helper or absolute linker symbol:   divdi3; body not reviewed (name-derived only) |
| `0x4000d310` | `__udivdi3` | architecture/compiler/runtime helper or absolute linker symbol:   udivdi3; body not reviewed (name-derived only) |
| `0x4000d770` | `__umoddi3` | architecture/compiler/runtime helper or absolute linker symbol:   umoddi3; body not reviewed (name-derived only) |
| `0x4000dbe0` | `_xtos_alloca_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos alloca handler; body not reviewed (name-derived only) |
| `0x4000dbe4` | `_xtos_syscall_handler` | architecture/compiler/runtime helper or absolute linker symbol:  xtos syscall handler; body not reviewed (name-derived only) |
| `0x4000dbf8` | `_xtos_p_none` | architecture/compiler/runtime helper or absolute linker symbol:  xtos p none; body not reviewed (name-derived only) |
| `0x4000dbfc` | `_xtos_set_intlevel` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set intlevel; body not reviewed (name-derived only) |
| `0x4000dc18` | `_xtos_set_min_intlevel` | architecture/compiler/runtime helper or absolute linker symbol:  xtos set min intlevel; body not reviewed (name-derived only) |
| `0x4000dc3c` | `_xtos_unhandled_interrupt` | architecture/compiler/runtime helper or absolute linker symbol:  xtos unhandled interrupt; body not reviewed (name-derived only) |
| `0x4000dc44` | `_xtos_unhandled_exception` | architecture/compiler/runtime helper or absolute linker symbol:  xtos unhandled exception; body not reviewed (name-derived only) |
| `0x4000dc54` | `_xtos_return_from_exc` | architecture/compiler/runtime helper or absolute linker symbol:  xtos return from exc; body not reviewed (name-derived only) |
| `0x4000dc88` | `__divsi3` | architecture/compiler/runtime helper or absolute linker symbol:   divsi3; body not reviewed (name-derived only) |
| `0x4000dcf0` | `__umulsidi3` | architecture/compiler/runtime helper or absolute linker symbol:   umulsidi3; body not reviewed (name-derived only) |
| `0x4000dd38` | `xthal_get_ccount` | architecture/compiler/runtime helper or absolute linker symbol: xthal get ccount; body not reviewed (name-derived only) |
| `0x4000dd40` | `xthal_set_ccompare` | architecture/compiler/runtime helper or absolute linker symbol: xthal set ccompare; body not reviewed (name-derived only) |
| `0x4000dd4c` | `xthal_get_ccompare` | architecture/compiler/runtime helper or absolute linker symbol: xthal get ccompare; body not reviewed (name-derived only) |
| `0x4000dd58` | `xthal_get_interrupt` | architecture/compiler/runtime helper or absolute linker symbol: xthal get interrupt; body not reviewed (name-derived only) |
| `0x4000dd58` | `xthal_get_intread` | architecture/compiler/runtime helper or absolute linker symbol: xthal get intread; body not reviewed (name-derived only) |
| `0x4000dd60` | `xthal_set_intclear` | architecture/compiler/runtime helper or absolute linker symbol: xthal set intclear; body not reviewed (name-derived only) |
| `0x4000dd68` | `rc4_skip` | runtime/library helper or named data: rc4 skip; body not reviewed (name-derived only) |
| `0x4000de84` | `bzero` | Zero a memory range; body not reviewed (name-derived only) |
| `0x4000dea8` | `memcmp` | Compare two byte ranges; body not reviewed (name-derived only) |
| `0x4000df48` | `memcpy` | Copy the requested number of memory bytes; body not reviewed (name-derived only) |
| `0x4000e04c` | `memmove` | Copy memory bytes allowing overlap; body not reviewed (name-derived only) |
| `0x4000e190` | `memset` | Fill memory with a repeated byte value; body not reviewed (name-derived only) |
| `0x4000e1e0` | `strstr` | Locate a substring; body not reviewed (name-derived only) |
| `0x4000e21c` | `__udivsi3` | architecture/compiler/runtime helper or absolute linker symbol:   udivsi3; body not reviewed (name-derived only) |
| `0x4000e268` | `__umodsi3` | architecture/compiler/runtime helper or absolute linker symbol:   umodsi3; body not reviewed (name-derived only) |
| `0x4000e2a4` | `__floatunsisf` | architecture/compiler/runtime helper or absolute linker symbol:   floatunsisf; body not reviewed (name-derived only) |
| `0x4000e2ac` | `__floatsisf` | architecture/compiler/runtime helper or absolute linker symbol:   floatsisf; body not reviewed (name-derived only) |
| `0x4000e2e8` | `__floatunsidf` | architecture/compiler/runtime helper or absolute linker symbol:   floatunsidf; body not reviewed (name-derived only) |
| `0x4000e2f0` | `__floatsidf` | architecture/compiler/runtime helper or absolute linker symbol:   floatsidf; body not reviewed (name-derived only) |
| `0x4000e320` | `xthal_spill_registers_into_stack_nw` | architecture/compiler/runtime helper or absolute linker symbol: xthal spill registers into stack nw; body not reviewed (name-derived only) |
| `0x4000e320` | `xthal_window_spill_nw` | architecture/compiler/runtime helper or absolute linker symbol: xthal window spill nw; body not reviewed (name-derived only) |
| `0x4000e324` | `xthal_window_spill` | architecture/compiler/runtime helper or absolute linker symbol: xthal window spill; body not reviewed (name-derived only) |
| `0x4000e328` | `_rom_store_table` | architecture/compiler/runtime helper or absolute linker symbol:  rom store table; body not reviewed (name-derived only) |
| `0x4000e388` | `_rom_store` | architecture/compiler/runtime helper or absolute linker symbol:  rom store; body not reviewed (name-derived only) |
| `0x60000200` | `SPI0` | SPI flash helper: SPI0; body not reviewed (name-derived only) |
