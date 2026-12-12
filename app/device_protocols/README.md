# Device protocol layer

Pure C, no HAL, allocation or blocking I/O. These modules are building blocks,
not complete peripheral drivers. Include this directory in application builds.

## TMC2209

tmc2209_protocol constructs four-byte read and eight-byte write frames and
validates an eight-byte response. Values are big-endian on wire. CRC consumes
each byte least-significant bit first with polynomial 0x07 and zero seed.
Replies must target master address 0xFF and the expected register.

The board transport must serialize requests, discard only the known transmitted
echo, switch direction after transmission completion, and bound response time.
Verify configuration writes via IFCNT and register readback. A successful UART
transmit is not proof that the driver accepted a write. Reset/fault readiness,
current calibration and pulse/holding sequencing are not implemented here.

## MAX31865 / PT1000

rtd_conversion checks the raw RTD fault bit, supplied fault-register flags and
rail codes before conversion. It uses the IEC alpha .00385 platinum curve with
fixed-iteration bisection. Specify the measured reference resistance in ohms.
The numerical conversion range is not the qualified probe/controller range.

The board driver must set 3-wire mode, appropriate mains rejection and thresholds,
sequence excitation/conversion/fault detection, and report fresh timestamps.
Zero fault flags cannot prove a completed fault-detection cycle. Input filtering,
lead matching, reference tolerance and probe error are outside this decoder.

## Sources

- https://www.analog.com/media/en/technical-documentation/data-sheets/tmc2209_datasheet_rev1.08.pdf
- https://www.analog.com/media/en/technical-documentation/data-sheets/max31865.pdf

Regression assertions cover frame validation, CRC corruption, IFCNT rollover,
known RTD resistance points, sensor stale/NaN/recovery and clock rollover. See
../RELEASE_STATUS.md for which checks have actually executed.
