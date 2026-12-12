# ARCTON EXV-100B — implementation handoff

This is tested integrated development source, not finished product firmware.
The CubeMX main loop now calls the application through `Core/Src/arcton_bsp.c`,
and Debug/Release images link. The generated commissioning-locked BIN/HEX keep
the motor disabled; they are not production releases.

## Reproduce the checks

From the workspace root in PowerShell:

```powershell
& '.\Arcton EXV100B_Controller\app\tests\build_checks.ps1' -ZigCompiler (Resolve-Path '.\work\toolchains\zig-0.13.0\zig-windows-x86_64-0.13.0\zig.exe').Path
```

The script compiles all application modules for Cortex-M4 with warnings treated
as errors, links a simulated-BSP ARM test image and executes Windows regressions.
ARM nosys syscall linker warnings apply to that non-deployable test image.
The Windows build retains Zig's default undefined-behavior trap checks; it does
not suppress assertions. Its successful terminal marker is ALL REGRESSIONS PASSED.

The regression-only synthetic P-T table and motor profile must never be copied
into a released profile library.

## Module ownership and integration order

1. Board initialization keeps ENN disabled. Configure protected I/O polarity,
   ADC gain/excitation/reference, chip selects and buses from a reviewed board map.
2. Bind device_protocols/max31865_driver to three independent SPI transactions.
   Preserve real conversion timestamps and fault invalidation in bsp_sensor_sample.
3. Bind device_protocols/tmc2209_driver to nonblocking PDN_UART transactions.
   Remove local echo, observe UART TC/turnaround, cancel transport before re-init.
   Derive the register plan from actual sense resistance and valve/microstep data.
   IFCNT/readback success does not prove a physically calibrated motor current.
4. Implement exact finite STEP pulse generation/completion/abort. Direction setup,
   enable delay, holding-current behavior and emergency arbitration require real
   scope/valve verification. Driver-ready is not position feedback.
5. Publish normalized, timestamped arcton_board_t observations in the main loop.
   Zero initialization is deliberately not a declaration of readiness. Connect
   self-test/commissioning evidence; do not set these flags true just to start.
6. Run arcton_app_process within its timing contract, independently of display,
   Flash, USB and bus traffic. Remove the hardware-baseline unconditional watchdog
   refresh only when this integration is completed and tested.
7. Mount a dedicated Flash journal region, at least two 4 KiB sectors, at/above
   offset8192. First two sectors remain reserved for configuration. Partition
   allocation must also reserve updater staging/rollback space before release.
   Bind W25Q128 retry operations directly to journal callbacks. Only one journal
   owns its Flash operation until completion. Mount is incremental and may take
   significant time on a large region; qualify queue overflow and boot timing.
8. Attach the event logger after app initialization. Call logging_process from a
   bounded lower-priority service slice. It performs one storage step per call;
   the transport itself must also meet its latency bound. UTC callback returns
   zero until RTC is known valid. Expose logging_dropped in diagnostics.
9. Take an immutable controller snapshot for each HMI frame and Modbus request.
   HMI scanlines require only480 bytes, not a full153600-byte framebuffer. Bind
   to a checked TFT panel transport; register_map is intentionally read-only.

## Modbus telemetry map, version1

Wire addresses are zero-based, function04. Multiword values are high-word first.
Scaled signed16 values use100 units per displayed engineering unit; 0x8000 means
invalid. Position is an estimated signed32 command count, 0xFFFFFFFF when unknown.

| Offset | Meaning |
|---|---|
| 0 | Map version1 |
| 1 | Controller state enum |
| 2 | Bits0 measurements valid,1 referenced,2 policy loaded,3 backup requested |
| 3–4 | Alarm bitmask, high/low |
| 5 | Suction pressure, centibar absolute |
| 6 | Suction temperature, centidegrees C |
| 7 | Dew saturation temperature, centidegrees C |
| 8 | Actual superheat, centikelvin |
| 9 | Target superheat, centikelvin |
| 10–11 | Estimated valve step position, high/low |
| 12 | Motion state enum |
| 13 | Timing fault |
| 14 | Driver initialization requested |
| 15 | Reserved zero |

Modbus frame engine supports03/04/06/16, but supported controller operations
depend on registered callbacks. Current telemetry adapter does not grant writes.
RS485 framing/baud/parity/address/DE timing must be bound and tested on the board.
There is no cryptographic authentication in Modbus RTU; a numeric command or role
enum is not authentication. Physical/service access policy remains to implement.

## Journal format1

Each64-byte record stays within one256-byte NOR program page:
magic[0..3], sequence[4..7], type[8..9], length[10..11], UTC seconds[12..15],
payload[16..55], CRC32[56..59], commit marker[60..63]. Integers are little-endian.
Body is written and verified before commit, then the complete record is verified.
Type1 event payload: uptime_ms32, fault16, detail16. Unknown UTC is0; uptime is
still present. Type2/3 are reserved for serialized base/optional trend records.
There is no continuous internal-MCU-Flash logging.

Power loss during a record can discard that newest uncommitted record. Recycling
an oldest sector intentionally loses its old history. RAM-only queued records
are not power-loss durable. Tests do not establish real Flash endurance/EMC safety.

## Still unfinished — do not hide these behind ready flags

- Calibrated STM32 pressure/MAX31865 acquisition, nonblocking verified TMC/Flash
  transports, and the physically independent backup interface. Finite TIM3 STEP
  completion plus basic UART/Flash primitives are integrated but not bench-qualified.
- TFT command transport and complete editable/commissioning/service UI.
- Released, traceable refrigerant datasets and qualified valve register profiles.
- Complete configuration schema/persistence for policy, libraries and calibration.
- Periodic trend capture, history browsing and USB export.
- Guarded writable Modbus map and real access-control implementation.
- Recovery-safe bootloader, authenticated firmware update and provisioning policy.
- Physical timing/current measurements, fault injection, bench valve tests,
  refrigeration performance tests and compliance qualification. Whole-project
  Debug/Release build/link is now clean; Release uses 32,812 bytes text, 124 bytes
  initialized data and 7,124 bytes BSS in the current commissioning-locked image.

Full portable implementation can progress without routed PCB artwork. Hardware
electrical constants and independent safety behavior cannot be validated that way.

## Primary protocol references

- https://www.modbus.org/modbus-specifications
- https://www.analog.com/media/en/technical-documentation/data-sheets/tmc2209_datasheet_rev1.08.pdf
- https://www.analog.com/media/en/technical-documentation/data-sheets/max31865.pdf
- https://www.winbond.com/resource-files/w25q128jv%20revg%2004082019%20plus.pdf
