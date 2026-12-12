# ARCTON EXV-100B software-in-the-loop simulator

This simulator compiles and executes the same portable C application used by the
STM32 project. Only the BSP and refrigeration plant are simulated. It is intended
for control/state-machine regression and fault testing before hardware exists.

The built-in P-T table, valve values and plant equations are deliberately marked
as synthetic. They are test fixtures, not R134a data, Danfoss valve approval or
evidence of refrigeration performance.

## Build and run

From the project root:

```powershell
& '.\simulator\build_simulator.ps1' -RunTests
```

Run one scenario and save 100 ms trend samples:

```powershell
& '.\simulator\build\arcton_sim.exe' --scenario load-step --duration 100 --csv '.\simulator\build\load-step.csv'
```

Available scenarios are `normal`, `load-step`, `sensor-fault`, `driver-fault`
and `power-cycle`. `--all` runs the complete acceptance set and returns a nonzero
process exit code if any scenario fails.

## Windows dashboard

Updated actual-renderer bench: http://127.0.0.1:8766 (the older mock-up used 8765).
Close the older browser tab. Use one live dashboard tab at a time: the local
server owns one simulated controller instance. Reset starts a fresh fixture and
configuration; toggling power preserves the simulated configuration flash.

The TFT canvas now displays RGB565 pixels produced directly by the existing
`app/hmi/hmi_view.c` renderer (`hmi_build_view`, `hmi_view_scanline`). No browser
screen templates or substitute UI values are used. The surrounding circuit and
plots show simulated plant ground truth, not additional firmware sensors.

Mouse/touch four-button inputs and keyboard arrows/Enter/Escape pass through
the actual C HMI debounce logic. Hold UP/DOWN for repeat. Buttons work while
paused by advancing simulation time during each press/release. Power loss blanks
the display, stops application execution, and aborts outstanding motor pulses.

IMPORTANT: the existing firmware UI is a basic text renderer, not the concept
artwork. UP/DOWN browse pages and BACK returns home. The Control page now has
one end-to-end parameter path: Installer access -> OK edit Target SH -> UP/DOWN
adjust in 0.1 K increments -> OK save or BACK cancel. Saving is permitted only
in STANDBY/WAIT_ENABLE and uses the controller's atomic external-flash config
record. The dashboard's "SIMULATOR AUTH TIER" is a test injection only; it is
not an authentication implementation and cannot exist in production.

The remaining service/profile/trend parameter groups are intentionally not fake
editable. The master list does not yet freeze their defaults, min/max ranges,
units or access permissions. Physical TFT transfer, driver protocols, analog
hardware and full thermodynamics are not emulated.

Run `node simulator/test_firmware_ui.js` after building to check all 11 page
frames, buttons, debounce, power blanking, backup closure and re-homing.

Double-click `START_SIMULATOR.bat` in the project root. It starts a local server
bound only to `127.0.0.1` and opens the dashboard in the default browser.

The live dashboard runs the same compiled SIL executable. It includes the
240x320 firmware HMI with interactive UP/DOWN/OK/BACK inputs, animated compressor-
condenser-EXV-evaporator circuit, live superheat/target/valve trends, adjustable
load, compressor/enable inputs, sensor/driver fault injection, power interruption
and independent backup-close visualization. It does not reimplement the controller
in JavaScript: browser controls step the persistent native C simulation process.

## What it verifies

- real startup, sensor validation, driver-init, homing and RUN state transitions;
- real PID/anti-windup/rate-limited step commands against a dynamic plant;
- open-loop position invalidation after driver fault or power interruption;
- sensor-fault handling, emergency backup request and mandatory re-homing;
- watchdog servicing and deterministic 10 ms application scheduling;
- CSV trends for independent inspection.

It cannot qualify motor current, valve mechanics, actual refrigerant data,
electrical protection, EMI/ESD, backup energy or refrigeration-system stability.
