# ARCTON EXV-100B — development candidate, 2026-09-16

**2026-12-12 update** [Current verification and remaining work](COMPLETION_AND_HARDWARE_TESTS.md)
supersedes the historical notes below. Clang/LLD builds for Windows and Cortex-M4
passed, as did the C regressions, five simulator scenarios and HMI checks. The
STM32 image remains commissioning-locked. Native CubeIDE GCC still fails to launch.

This source tree is incomplete. It must not be treated as a released EXV
controller or flashed as a working refrigeration controller. Earlier descriptions
of this tree as complete or production-ready were inaccurate.

## Latest implementation batch

- Existing application integration was preserved and exercised in host tests.
  Fixed emergency-trigger latching, stopped acknowledgement/re-homing recovery,
  commissioning revocation, homing readiness loss and deferred safe-position moves.
- Added bounded MAX31865 acquisition/fault-detection state machine, TMC2209
  verified initialization/health polling, and W25Q128 SPI read/program/erase driver.
  A first STM32 BSP now binds finite TIM3 STEP pulses, EN/DIR/DIAG, blocking
  PDN_UART primitives, configuration Flash, RTC, buttons, USB service and watchdog.
  Calibrated sensors and the asynchronous production transports remain locked.
- Added Modbus RTU frame handling (03/04/06/16), CRC, receive-gap/overflow handling,
  and versioned read-only controller telemetry map. Parameter-command integration
  is not implemented merely by providing protocol write callbacks.
- Added scanline RGB565 UI renderer and snapshot-backed live/status/alarm pages.
  Editing, trend plots, complete commissioning UX and panel transport remain.
- Added persistent Flash journal with record CRC, commit marker, incremental
  mount, circular sector reuse and bounded event queue with dropped-record count.
  RTC binding, trend scheduling/export and board storage scheduling remain.
- Added pressure conversion with explicit excitation/reference/scaling data,
  ADC clipping checks and distinct absolute/gauge/sealed-gauge references.
- Unknown service commands now fail closed rather than inheriting permission
  from their numeric range.

## Earlier changes retained

- Sensor service now requires coherent acquisition timestamps; repeated cached
  samples cannot refresh freshness or repeatedly advance the filter. Nonfinite,
  stale and absent samples are invalidated; recovery resets the filter.
- TMC2209 UART datagram codec added: read/write construction, reply CRC/address/
  length/register checks and modulo-256 IFCNT comparison. This is NOT yet a
  complete board driver by itself. The new driver module now supplies verified
  setup/health sequencing above this codec.
- PT1000 IEC-curve conversion and MAX31865 raw/fault decoding added. Physical
  excitation, SPI acquisition and sensor calibration remain BSP work.
- SPI3 corrected in both .ioc and Core/Src/spi.c to mode 1, APB1/16 (2.625 MHz
  with the existing 42 MHz APB1 clock). CubeMX regeneration not yet checked.
- PID output direction corrected: positive steps open for excessive superheat.
- Nonfinite control inputs rejected; output-limit conditional integration added.
- Motion commits commanded-step position only on confirmed successful completion.
- Motion abort/failure/timeout invalidates reference; homing references mechanical
  zero, separately from the operating minimum.
- Configuration encoded without struct-padding CRC dependence.
- Alternate-sector save verifies the body, then writes a commit marker. The
  previously committed sector stays intact during a failed write.
- Pressure interpolation rejects nonfinite values, invalid side selection, and
  malformed/nonmonotonic tables. Application expects absolute pressure.
- Separate guarded startup sequence and per-channel threshold protection modules.
- Four-button debounce, directional repeat, one-shot OK, and privilege timeout.

## Verification actually performed

All application C translation units compiled with the installed STM32CubeIDE
ARM GCC 14.3.1 for Cortex-M4, using C11, Wall, Wextra, Werror and Wpedantic.
An archive was built at ../build-app-checks/libarcton_app_candidate.a.

The simulated-BSP regression executable linked at
../build-app-checks/regression-arm.elf. It is a test executable, NOT an MCU
firmware image. Newlib nosys produced unimplemented system-call linker warnings.
Host regression tests now execute successfully using the workspace Zig 0.13.0
C compiler, targeting baseline x86-64 Windows. Assertions cover control direction,
motion completion/timeouts, startup/emergency/recovery, sensor freshness, HMI
input/render bounds, TMC write verification/faults/timeouts, RTD sequencing,
Modbus framing/requests, pressure scaling, Flash driver behavior and persistence.
Configuration tests inject write failure at 32 byte boundaries; journal tests
inject at 64 byte boundaries and exercise restart, wrap and queue overflow.
These are simulated transports/storage, not measurements on real hardware.
No hardware tests or refrigeration tests were run. The complete CubeIDE project
now links in Debug and Release with zero compiler warnings. The Release ELF is
converted to explicitly named commissioning-locked HEX/BIN artifacts; these are
not released controller firmware and cannot enter RUN.

Reproduce: run tests/build_checks.ps1. To execute tests on Windows, pass an
installed host GCC-compatible compiler via -HostCompiler, or the workspace Zig
executable via -ZigCompiler. See IMPLEMENTATION_HANDOFF.md for the command.

## Integrated candidate status and release blockers

| Area | Actual status |
|---|---|
| app/core/app.c | Guarded sequence/PID/motion integrated, host-tested and called by the CubeMX main loop |
| Protection actions | Direction inhibition and controlled-safe/emergency paths implemented; application-specific precedence and real timing qualification pending |
| Sensor freshness | Timestamp-aware service implemented; real BSP must implement bsp_sensor_sample with acquisition timestamp/status |
| Refrigerants | No released P-T dataset; CRC approval/provenance policy unimplemented |
| Valve profiles | Structural checks only; no validated manufacturer profiles |
| Device drivers | Portable TMC/MAX31865/W25Q128 state machines implemented; finite TIM3 pulse and basic Flash/UART STM32 bindings compile; calibrated sensor acquisition, verified asynchronous bus scheduling and TFT transport pending |
| HMI | Debounce and basic scanline live/status rendering implemented; full menus/editing/authentication/trend plots pending |
| Logging | Event queue and persistent journal implemented; RTC binding, periodic trend capture/export and board integration pending |
| Modbus | RTU frame engine and read-only telemetry map implemented; UART/DE binding and controlled writable parameters pending |
| USB | Cube MSC host state machine is serviced; settings transactions and validated firmware updater unimplemented |
| Configuration | Runtime Target-SH save uses cooperative dual-slot transaction; new revision awaits compilation/tests. Legacy synchronous API remains boot/fixture-only. Full configuration schema and shared Flash ownership remain pending. |
| Backup | Hardware architecture concept; module status/trigger BSP and arbitration pending |
| Build integration | Debug and Release whole-project images build at zero errors/warnings; Release output is intentionally commissioning-locked |
| Control qualification | Bounded PID exists; adaptive tuning/anti-hunting behavior and refrigeration-envelope qualification are not complete |

## Firmware-first hardware contract decisions

PCB routing can follow firmware. A finished schematic is not a prerequisite to
complete portable logic and UI. Before physical drivers are finalized, record:

1. TFT controller, panel offsets/orientation, pixel format and supported SPI rate.
2. Flash capacity, sector/page geometry and command set. Current config candidate
   assumes independent 4096-byte erase sectors at offsets 0 and 4096; reserve
   both sectors, and keep logs outside them.
3. Use internal STM32 RTC with VBAT/LSE unless an external RTC is explicitly
   selected. I2C pin labels alone do not establish an external RTC device.
4. Pressure transducer ranges and absolute/gauge reference, front-end scaling,
   ADC reference scheme and RTD reference resistor values.
5. Valve current, pulse units/microstepping, homing allowance/rate and application
   stop/emergency position. Disabled motor is not equivalent to closed valve.
6. Defined polarity/meaning of protected digital inputs and backup status.

No exact part number, valid refrigerant table, safe valve position, independent
safety mechanism or physical sensor has been inferred from a pin label.

## Why the current image is commissioning-locked

The firmware-first map now proposes PD7..PD14 for the eight active-high protected
digital inputs and PE8..PE13 for the six active-high outputs. These assignments,
front-end polarities and reset-state electrical behavior are not yet schematic-
reviewed or bench-verified. The design also has no qualified valve register/current
profile, released refrigerant P-T dataset, pressure scaling/calibration or
confirmed TFT initialization data. The board port therefore publishes
`commissioned=false`, `self_test_ok=false` and `driver_ready=false`; ENN stays
disabled. Do not bypass these values in software.
