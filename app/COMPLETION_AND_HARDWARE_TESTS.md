# ARCTON EXV-100B completion record

## Current verification on 12 December 2026

Run from the controller directory under PowerShell 7.

```powershell
./app/tests/verify.ps1
./app/tests/verify.ps1 -Arm
```

Both commands passed in this workspace. The first rebuilt the host tests and
simulator, passed the C regressions, five simulated scenarios and 11-page
firmware HMI test. The second compiled the Cube Release source list with
Clang, assembled startup, linked with LLD and checked the binary size, initial
stack pointer and reset vector. No target execution or bench measurements.

The script invokes the Clang frontend and LLD shipped with workspace Zig 0.13.
Keep the existing simulator/build/zig-cache/o Windows runtime libraries,
Release/objects.list and Release/Core/Src/subdir.mk. The Cortex build uses
the installed ST hard-float libraries. Regenerate the Release manifests when
changing source files or include directories. This workaround does not repair
the Windows launch error for CubeIDE GCC. The LLD layout copy removes the GNU
READONLY annotation, places GOT in initialized data and marks heap/stack NOLOAD.
The original Flash and RAM regions are retained.

Current build-app-checks/arm-clang/locked.bin is 48732 bytes. SHA256
0F21B438FB39F25B6E454B03CE21C78C2A5036292381D7B381663B8CF6433DB1.
Commissioning, driver readiness and self-test remain inhibited on the STM32.
The linker may discard unreachable features. The normal CubeIDE outputs remain old.

### Portable firmware revision 2

System Info > OK opens the parameter list. UP/DOWN selects a setting, OK edits
and saves, BACK cancels. Wait for a referenced, stopped valve to finish its safe
move. Simulator role selection is a test facility. External service integration
must authenticate and expire sessions before passing access levels to the API.

| Holding offset | Raw setting | Minimum access |
|---|---|---|
| 100,101 | target, startup SH in tenths K | installer |
| 102 | deadband in hundredths K | service |
| 103..105 | Kp, Ki and Kd in hundredths | service |
| 106 | maximum steps per update | service |
| 107 | adaptive damping, 0 off or 1 on | service |
| 108 | log period in seconds | installer |
| 109 | temperature 0 C, 1 F, 2 K | installer |
| 110 | pressure 0 bar absolute, 1 psia | installer |

Use FC03 to read, FC06 or single-register FC16 to submit. Confirm by reading
after completion. Original offset 9 retains centikelvin. Bounds and roles are
development choices in app/config/config.c. Schema 2 reads schema 1, then writes
64 bytes on the next save. Old firmware ignores v2 records. Back up both slots
before upgrading. Tests cover all 64 interrupted program positions and legacy
fallback. Avoid downgrading after migration.

The optional anti-hunting mode uses successive error sign changes to reduce
output by up to half. It recovers one step per five quiet seconds. It starts
disabled. This is a candidate control strategy, awaiting plant qualification.
The service jog C API requires explicit confirmation, both machine signals off,
a qualified profile and valid interlocks. Its five-second timeout requests a
safe stop. Interrupted motion invalidates reference. No physical jog UI is wired.

Generated HEOS profiles use CoolProp 7.2.0. Run app/tools/pt_tables.py with
that version installed to reproduce app/profiles/pt_data.inc. IDs 1001..1007
are R134a, R32, R410A, R407C, R404A, R507A and R1234ze(E). Each table has
41 knots per phase from -40 through 40 C at two-degree spacing. CRC checks
cover the two float32 arrays on little-endian targets. The generator compared
5040 intermediate points to the same library, maximum sampled error 0.02133 K.
C tests check knots, CRC and lower bounds. This is not independent validation.
Simulator 9001 stays synthetic. Qualification and selection remain separate.

The simulator exports committed journal rows at /history.csv. Unknown UTC is
zero. The endpoint was exercised with live simulated events and trends.

Remaining product software includes the rest of the 32 parameter groups,
autotuning, calibration and guided commissioning, profile selection and approval,
production session authentication, signed update and recovery, optional-channel
trend records and USB service integration. The current test build has no
production signing keys or validated hardware policies. The earlier backlog
below is historical wherever superseded by this section.

### Earlier portable behavior

- Driver initialization rechecks commissioning and sensors before homing.
- The HMI shows profile and service data, with 60 one-second superheat samples.
  Invalid samples leave gaps. Display clips at 0 and 30 K.
- The simulator mounts an 8 KiB journal at offset 8192. Config saves wait for
  the pending journal operation before taking Flash ownership. Type 2 trends
  record every 10 seconds. The 34-byte little-endian payload stores uptime ms,
  five float32 values (absolute suction pressure, suction temperature, dew,
  actual and target SH), int32 position, uint32 alarm mask, state byte and flags
  (bits 0 to 2 indicate valid measurement, referenced and compressor running).
  Unknown UTC is zero. The board requires its own reviewed partition and RTC.
- Proposed Modbus holding offset 9 accepts unicast FC06 or single-word FC16
  in centikelvin, 100 to 3000 in increments of 10. Only a trusted local
  installer or higher session may submit a stopped-state change. The reply
  means queued. Confirm the committed target via FC04 offset 9. Board serial
  binding and authentication remain outstanding. The tests supply the role.
- Integration tests exercise journal records, invalid-region rejection, a
  busy Flash during an installer save, invalid graph samples and startup guards.

The original notes below describe the earlier implementation. Shared Flash
arbitration, basic trend scheduling and the target-only write adapter above
supersede those portions of the earlier backlog.

## Implemented in this batch

- Settings-save request progresses through two slot reads, inactive-sector erase,
  body write, body verification, commit and final verification. Each process call
  performs at most one storage retry operation. The previous committed sector is
  preserved; the live setting changes only after the complete new record verifies.
- HMI reports saving, successful save or storage failure. Another save is rejected
  while one is pending; startup is held until the accepted stopped-state save ends.
- STM32 runtime save binds to the existing W25Q128 state machine. Each call makes
  at most one SPI transaction with a 1 ms HAL timeout; program/erase busy polling
  yields to later main-loop iterations. Real timing still needs scope measurement.
- Installer inactivity expiry is checked before processing input. Revoking access
  clears an uncommitted edit and pending edit request.
- Added regression cases for reboot at every save phase, partial writes at every
  body/commit byte, repeated busy responses, one storage call per process step,
  invalid values and expiry/revocation during editing. Updated simulator UI test
  to wait for asynchronous save completion.

The legacy synchronous config API remains for boot/host fixtures. Do not call it
from runtime control. Async storage has a single owner: do not run a journal or
another client on the same Flash while a configuration transaction is pending.
Journal scheduling/arbitration is still unfinished, not silently enabled here.

## Historical failures of the original build commands

Use the verified commands at the top of this document for the current build.

- `app/tests/build_checks.ps1` was attempted: installed ARM GCC failed to launch
  with Windows `Illegal System DLL Relocation`.
- `simulator/build_simulator.ps1 -RunTests` was attempted: Zig compilation failed
  with `Unexpected` diagnostics. A separate syntax-check attempt also failed in
  compiler subprocesses/cache handling, including permission and FileNotFound errors.
- Retrying with temporary/cache directories inside the workspace did not resolve
  compiler failures. Repair/replace the affected compiler environment before
  interpreting any old regression results as evidence for this source revision.

From the project root, rerun after toolchain repair:

```powershell
& '.\app\tests\build_checks.ps1' -ZigCompiler (Resolve-Path '..\work\toolchains\zig-0.13.0\zig-windows-x86_64-0.13.0\zig.exe').Path
& '.\simulator\build_simulator.ps1' -RunTests
node '.\simulator\test_firmware_ui.js'
```

Then build the actual CubeIDE Debug and Release configurations and verify that
artifacts were regenerated from this revision. Host and ARM test executables are
not deployable controller images.

## Software still to complete before hardware acceptance

| Work | Required implementation / input |
|---|---|
| Sensor acquisition | Bind ADC and all MAX31865 channels; coherent conversion timestamps, faults, calibration, optional-channel presence. Requires exact ADC channel wiring, front-end ratios/excitation/reference, transducer range/reference, RTD reference and RC settling values. |
| TMC2209 | Nonblocking UART/echo/turnaround, verified configuration and health polling; derive current registers from actual sense resistor and valve/pulse units. Requires frozen driver schematic and approved valve parameters. |
| TFT/HMI | Real panel initialization and scanline SPI transport, complete parameter menus, trends, commissioning and service screens. Requires supplier panel revision/init and approved complete parameter schema. |
| Parameters/access | Versioned policy/calibration/library persistence, cross-validation, access/provisioning and guarded manual control. Role injection in the simulator is not production authentication. |
| RS485 | UART RX/TX, DE/TC timing, framing/error recovery; wire the existing frame engine and telemetry; implement approved writable parameter map. |
| USB/update | Resolve PC-service device vs existing MSC-host baseline. Implement the selected service, export and recovery-safe update path, image authentication/provisioning and Flash layout. |
| Logging | Timestamp validity, periodic trend serialization, journal mounting, bounded storage ownership/arbitration, export/history and storage-error diagnostics. |
| Libraries | Released traceable refrigerant P-T data with dew/bubble definitions, units and error bounds; actual valve/current/homing profiles. Simulator ID 9001 data must remain simulator-only. |
| Control | Freeze protection thresholds/precedence, stop/restart/startup behavior, tuning/adaptation and anti-hunting requirements; executable acceptance cases. |
| Backup/readiness | Define backup status/trigger truth table and independent driver arbitration; readiness may depend only on validated acquisition, driver initialization and commissioned configuration. |

These are remaining software deliverables, not items that hardware testing alone
will finish. The two upstream USB requirements conflict; neither should be
removed merely because a previous review called the other one correct.

## Hardware testing after the above software is integrated

| Test | Procedure and evidence required |
|---|---|
| Power/reset | Sweep the approved supply range, ripple, starts/stops and brownouts. Capture all rails, reset and EN/STEP. Confirm no unintended motion and deliberate re-homing after restart. Resolve the 18-32 V input vs driver VM contract first. |
| Driver/valve | Scope STEP count/rate/pulse width, DIR setup, EN timing and coil current. Confirm direction, microstep-to-travel conversion, finite pulse completion, holding-current behavior and homing with the real valve under load. |
| Sensors | Use a calibrated pressure source and RTD simulator/resistors over the declared range. Inject open, short, cable mismatch, stale acquisition, supply/reference variation and optional-sensor absence; record error and fault-detection time. |
| Scheduler/watchdog | Measure worst-case control jitter and loop duration during display redraw, Flash erase/program, USB and Modbus traffic. Inject stalled buses; check watchdog behavior and recovery. |
| Persistence/logging | Interrupt power through erase/body/commit/verification and log-sector reuse. Verify only complete records are selected, prior configuration survives incomplete saves, and queue overflow is reported. |
| Backup closure | Remove controller power and separately stop/reset the MCU. Confirm independent trigger, sufficient stored energy and power-driver arbitration deliver the approved application-safe position. |
| Communications | Test electrical RS485 polarity/termination, cable length, noise, partial/invalid frames, baud/parity and DE turnaround. Exercise USB connection/removal and interrupted updates with the selected role. |
| Display/buttons/RTC | Confirm panel offsets/orientation/colors, long key holds, simultaneous buttons, service expiry, invalid clock and VBAT retention. Verify UI error messages reflect actual hardware faults. |
| Refrigeration rig | Log startup, steady load, load steps, compressor cycling, pressure/temperature limits and fault recovery. Measure superheat deviation/settling, hunting and flooding/starvation behavior across the declared envelope. |
| Environmental/machine | Test thermal load, valve cable faults, EMC/ESD and machine interlocks. Independently verify HP cutout/compressor protection remain effective without this controller. |

Set numeric acceptance limits before each campaign using the frozen component
ratings and intended machine envelope. Record board revision, firmware checksum,
configuration/profile revision, instruments, captures and pass/fail. Simulation
cannot supply these measurements.

## Inputs needed to finish the hardware-specific implementation

1. Final schematic/BOM or an approved electrical interface document: sensor ranges,
   ADC scaling/reference, TMC sense resistor and wiring, protected I/O polarities,
   supply range and backup arbitration.
2. Confirmed panel module revision and supplier initialization information.
3. USB role decision and full parameter schema (defaults, ranges, access, persistence).
4. Qualified first valve specification and traceable refrigerant dataset/license;
   explicit machine-safe position and operating/protection envelope.

Existing proposed baseline values are development assumptions, not measured or
approved production values. Keep the commissioning locks intact while resolving them.
