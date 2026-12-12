# ARCTON EXV-100B — proposed development baseline R1

Date: 2026-09-16. User delegated recommendations to engineering.
These are development selections, not a released BOM, validated compatibility
list, completed firmware, or authorization to purchase components.

## Selected direction

Proposed machine-I/O MCU allocation (must be frozen with the schematic before
PCB routing): PD7 compressor, PD8 remote enable, PD9 external fault, PD10 HP/LP
healthy interlock, PD11 backup status, PD12 service, PD13/PD14 spare inputs;
PE8 status LED, PE9 fault LED, PE10 communication LED, PE11 backup-close request,
PE12/PE13 spare outputs. Firmware currently defines all as active-high; inputs
use pulldowns and outputs boot low. Protected 24 V interface circuitry must make
those logic states electrically valid and fail safe. PE11 is only a request—the
ARCTON EXV-BU power-fail closure path must also work without MCU execution.

| Area | Development baseline | Qualification still needed |
|---|---|---|
| MCU | Retain STM32F407VET6 and CubeMX project | Integrated timing, memory and watchdog tests |
| Valve driver | Retain TMC2209; STEP/DIR and single-wire PDN_UART | Sense resistor/current calibration, thermal and cable tests |
| Power | External regulated 24 V PSU; retain LMR33630ADDA and TLV75533PDBVR direction | Load/thermal budget, inrush, EMC and motor regeneration |
| Display | Winstar WF0200BSYAJDNN0, 2-inch 240x320 IPS, ST7789-family, non-touch | Supplier-controlled panel datasheet, revision, initialization, offsets and backlight circuit |
| Buttons | UP / DOWN / OK / BACK | ESD, debounce and usability tests |
| RTDs | Three MAX31865 channels, 3-wire PT1000; Class A probes as procurement target | Cable matching, calibrated system accuracy and open/short fault injection |
| RTD reference | 4.000 kohm precision reference; 0.01% and low TCR design target | Actual resistor sourcing, range and complete error budget |
| Pressure | 5 V ratiometric Danfoss DST P110 family | Exact range, pressure reference, connector and order code matched to application |
| Flash | Winbond W25Q128JV family, 128 Mbit / 16 MiB, conventional SPI | Industrial order code/package, geometry/commands and endurance qualification |
| RTC | STM32 internal RTC, LSE and VBAT | Backup source, accuracy and invalid-time handling |
| Communications | Protected RS485 Modbus RTU; existing USB host MSC direction | USB electrical/CC/ESD implementation and recovery-safe service workflow |
| Backup | Optional ARCTON EXV-BU, independent hardware trigger | Energy sizing, power-driver arbitration and closure at worst-case load |

Display supplier lists -20 to +70 C operation. This does not qualify the entire
controller for that range, and cannot support a -40 C controller claim.

TMC2209 operational supply maximum is 29 V. A nominal 24 V label alone is not
adequate protection: verify tolerance, transients and regeneration. If 18–32 V
input remains a requirement, retain EXV POWER CONVERTER — TBD and feed regulated
VM, never direct 32 V. Keep hardware overvoltage protection a schematic requirement.

MAX31865 SPI must use a supported mode (1 or 3), at no more than 5 MHz.
Implementation follow-up: SPI3 was changed from mode 0 / 21 MHz to mode 1 /
2.625 MHz in the .ioc and generated SPI source. Regeneration and physical bus
operation still require verification.

## First valve and application

Use Danfoss ETS 12C as the first electrical/bench qualification reference, not
as a universal refrigeration sizing recommendation. Manufacturer data lists:

- Bipolar motor; 600 full steps total travel.
- 800 mA peak / 600 mA RMS per phase; verify actual waveform/current convention.
- Recommended 240 full steps/s; initialization closes 628 full steps.
- No permanent holding current needed; observe the manufacturer's post-motion
  current and operating-duty restrictions.

Keep full-step travel units distinct from STEP pulses and microsteps. Translate
explicitly in each approved profile; never reuse an illustrative 1600-step UI value.
Do not enable a profile until motor current, direction, travel and homing have
been checked on the actual valve. Stall diagnostics are not position feedback.

First control qualification: single evaporator DX cooling, initially a chiller
test rig. Reversing heat-pump sequences, hot-gas defrost coordination and other
applications require separate behavior specifications and qualification.
Safe valve position is machine/application dependent. Independent machine
pressure cutouts and compressor protection remain mandatory system boundaries.

## Refrigerant library release policy

Initial qualification target: R134a for the first rig. Next data-library targets:
R513A, R450A, R407C, R410A, R404A, R507A, R448A and R449A. This is a development
backlog, not a recommendation to select a refrigerant for a new installation.
R32, R454B and R1234ze(E) are later qualification targets; thermodynamic support
must not be represented as approval of equipment for flammable refrigerants.
CO2 and ammonia applications are outside the initial qualification scope.

Use traceable, redistribution-permitted P-T data with source/version/checksum,
temperature and pressure bounds, interpolation error tests and explicit phase
convention. Use dew-point saturation for evaporator outlet superheat of blends;
preserve bubble-point data separately where needed. Internal pressure is absolute;
do not silently treat gauge or sealed-gauge sensor output as absolute pressure.
No extrapolation or selectable placeholder profiles in released operation.

## Competitive acceptance criteria

Benchmark against published Danfoss EKE 100 and Carel EVD functions, without
claiming equivalent proprietary algorithms or proven equal performance.

1. Repeatable commissioning: verified valve, refrigerant and sensor configuration;
   output remains inhibited until essential configuration is valid.
2. Deterministic superheat control with bounded adaptation, anti-windup,
   anti-hunting, motion-rate limits and defined protection precedence.
3. Reliable startup, compressor stop/restart and reference recovery after power
   loss. No reuse of untrusted open-loop position.
4. Sensor open/short/stale/out-of-range detection, driver fault handling, MOP,
   LOP, LowSH and HighSH with explicit delay, hysteresis and recovery policies.
5. Readable HMI: actual/target SH, sensor validity, commanded valve estimate,
   alarms with cause/action, guided setup and guarded service/manual operation.
   Do not label configured motor current as measured current.
6. Durable parameter storage, timestamped events/trends, bounded logging latency,
   Modbus diagnostics and interrupted-update recovery.
7. Release evidence: executable regression results; measured scheduler jitter;
   valve/cable/temperature tests; sensor fault injection; interrupted saves and
   updates; repeated brownout/homing cycles; loaded refrigeration testing across
   the declared operating envelope. Establish quantitative limits before tests.

Firmware development can continue against this contract before PCB routing.
Actual hardware and refrigeration qualification are still required for release.
See RELEASE_STATUS.md for the current implementation gaps.

## Primary references

- Danfoss EKE 100: https://assets.danfoss.com/documents/latest/419559/AI437128556700en-000202.pdf
- Danfoss ETS Colibri: https://assets.danfoss.com/documents/latest/527537/AI246886497271en-000803.pdf
- TMC2209: https://www.analog.com/media/en/technical-documentation/data-sheets/tmc2209_datasheet_rev1.08.pdf
- MAX31865: https://www.analog.com/media/en/technical-documentation/data-sheets/max31865.pdf
- Display: https://www.winstar.com.tw/products/tft-lcd/ips-tft/wf0200bsyajdnn0.html
- DST P110: https://assets.danfoss.com/documents/latest/358709/AI277436397784en-001201.pdf
- Flash: https://www.winbond.com/hq/product/code-storage-flash/qspi-nor/w25q-jv/?__locale=en&partNo=W25Q128JVBIQG
