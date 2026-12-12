# ARCTON EXV-100B portable application layer

**Development candidate; integration is incomplete.** Read [RELEASE_STATUS.md](RELEASE_STATUS.md)
for the actual implementation and verification status. The integration outline
below is a future workflow, not a claim that the current scaffold is operable.

`app/` contains deterministic, cooperative application logic. It contains no STM32 HAL calls; all hardware access is through `bsp_api/bsp_api.h`.

## Fixed task timing

| Period | Work |
|---:|---|
| 10 ms | EXV motion completion/state handling |
| 100 ms | sensor acquisition/validation, HMI and service transports |
| 500 ms | superheat PID and protected EXV position update |
| low priority | flash trend/event write handling |

## Integration

1. Once release gaps are resolved, add application sources to the CubeIDE build.
   Exclude `app/tests` entirely: it defines a simulated BSP and its own main.
   Add the application module directories to the include paths.
2. Implement every function in `bsp_api.h` in a board-only source file. Do not place application policy in the BSP.
3. Provide validated refrigerant and valve profiles; call `arcton_app_init()` once after CubeMX peripheral initialization.
4. Call `arcton_app_process()` from the cooperative main loop.
5. Keep backup closure hardware independent. The firmware may request it, but must never be its sole activation method.

## State model

```mermaid
stateDiagram-v2
  [*] --> POWER_UP
  POWER_UP --> SELF_TEST
  SELF_TEST --> COMMISSIONING_REQUIRED: invalid configuration
  SELF_TEST --> SENSOR_VALIDATION
  SENSOR_VALIDATION --> DRIVER_INIT
  DRIVER_INIT --> HOMING
  HOMING --> WAIT_ENABLE
  WAIT_ENABLE --> STARTUP_CONTROL: compressor + enable
  STARTUP_CONTROL --> NORMAL_CONTROL
  NORMAL_CONTROL --> PROTECTION_ACTIVE: protection event
  PROTECTION_ACTIVE --> FAULT: latched / unrecoverable
  PROTECTION_ACTIVE --> WAIT_ENABLE: recovered delay complete
  NORMAL_CONTROL --> EMERGENCY: power-fail / hardware emergency
```

## Open board items

- Complete protected machine-I/O pin mapping and backup-close status/trigger circuits.
- Validate PT tables and valve profiles; production profiles require CRC and authorization.
- Implement external-flash atomic dual-slot configuration, trend ring and event ring.
- Implement Modbus register map and signed USB package/update verification before field release.
