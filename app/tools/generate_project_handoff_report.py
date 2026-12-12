from pathlib import Path
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, PageBreak, Table, TableStyle, HRFlowable
from reportlab.lib.colors import HexColor

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "output" / "pdf" / "ARCTON_EXV-100B_Project_Handoff_Report.pdf"
NAVY, BLUE, PALE = HexColor("#10283F"), HexColor("#1786C8"), HexColor("#EAF3F8")
INK, MUTED = HexColor("#203241"), HexColor("#526777")
styles = getSampleStyleSheet()
styles.add(ParagraphStyle(name="Cover", parent=styles["Title"], fontName="Helvetica-Bold", fontSize=28, leading=34, textColor=NAVY, alignment=TA_LEFT, spaceAfter=9))
styles.add(ParagraphStyle(name="Sub", parent=styles["Normal"], fontSize=14, leading=20, textColor=MUTED, spaceAfter=14))
styles.add(ParagraphStyle(name="H1x", parent=styles["Heading1"], fontSize=19, leading=23, textColor=NAVY, spaceAfter=10))
styles.add(ParagraphStyle(name="H2x", parent=styles["Heading2"], fontSize=12, leading=15, textColor=BLUE, spaceBefore=7, spaceAfter=5))
styles.add(ParagraphStyle(name="Bodyx", parent=styles["BodyText"], fontSize=9.2, leading=13, textColor=INK, spaceAfter=6))
styles.add(ParagraphStyle(name="Smallx", parent=styles["BodyText"], fontSize=7.8, leading=10, textColor=MUTED, spaceAfter=3))
styles.add(ParagraphStyle(name="Cellx", parent=styles["BodyText"], fontSize=7.5, leading=9.5, textColor=INK, spaceAfter=0))
styles.add(ParagraphStyle(name="Headx", parent=styles["BodyText"], fontName="Helvetica-Bold", fontSize=7.8, leading=9.5, textColor=colors.white, spaceAfter=0))
styles.add(ParagraphStyle(name="Calloutx", parent=styles["BodyText"], fontName="Helvetica-Bold", fontSize=9.3, leading=13, textColor=NAVY, borderColor=BLUE, borderWidth=.8, borderPadding=8, backColor=PALE, spaceBefore=6, spaceAfter=9))
styles.add(ParagraphStyle(name="CodeX", parent=styles["Code"], fontName="Courier", fontSize=7.0, leading=9.2, textColor=INK, backColor=HexColor("#F2F5F7"), borderPadding=6, spaceBefore=4, spaceAfter=7))

def P(s, style="Bodyx"): return Paragraph(s, styles[style])
def grid(headers, rows, widths):
    data = [[P(str(v), "Headx") for v in headers]] + [[P(str(v), "Cellx") for v in row] for row in rows]
    t = Table(data, colWidths=widths, repeatRows=1, hAlign="LEFT")
    t.setStyle(TableStyle([
        ("BACKGROUND",(0,0),(-1,0),NAVY),("VALIGN",(0,0),(-1,-1),"TOP"),
        ("GRID",(0,0),(-1,-1),.35,HexColor("#C7D4DC")),
        ("LEFTPADDING",(0,0),(-1,-1),5),("RIGHTPADDING",(0,0),(-1,-1),5),
        ("TOPPADDING",(0,0),(-1,-1),4),("BOTTOMPADDING",(0,0),(-1,-1),4),
        ("ROWBACKGROUNDS",(0,1),(-1,-1),[colors.white,HexColor("#F4F8FA")])]))
    return t
def footer(c, d):
    c.saveState(); w,h=A4
    c.setStrokeColor(HexColor("#D4E0E6")); c.line(17*mm,15*mm,w-17*mm,15*mm)
    c.setFont("Helvetica",7.2); c.setFillColor(MUTED)
    c.drawString(17*mm,10*mm,"ITHERIS Technologies | ARCTON EXV-100B | Engineering handoff")
    c.drawRightString(w-17*mm,10*mm,f"10 October 2026 | {d.page}")
    c.restoreState()

story=[]
story += [Spacer(1,20*mm),P("ARCTON <font color='#1786C8'>EXV-100B</font>","Cover"),
 P("Electronic Expansion Valve Controller<br/>Project continuation and AI handoff report","Sub"),
 HRFlowable(width="100%",thickness=2,color=HexColor("#54C6E8"),spaceAfter=14),
 P("Purpose","H2x"),
 P("This report transfers the current engineering context to another AI or engineer. It summarizes product intent, current source, simulator behavior, evidence collected, and the concrete work remaining. It is a dated project snapshot, not a released specification; inspect the source tree before making changes."),
 Spacer(1,5*mm),P("MATURITY: DEVELOPMENT CANDIDATE - NOT PRODUCTION READY","Calloutx"),
 P("Portable controller logic and the software-in-the-loop simulator build and pass the described software regressions. The STM32 board port intentionally keeps commissioning, sensor validity, and driver readiness false, so it cannot enter RUN. No physical board, valve, sensor chain, backup module, EMC, or refrigeration-system test has been qualified."),
 Spacer(1,5*mm),grid(["Baseline","Current status"],[
 ["MCU / EXV driver","STM32F407VET6 / TMC2209 selected"],
 ["Power","External 230 VAC to 24 VDC PSU; on-board 5 V and 3.3 V regulation planned"],
 ["HMI","2 inch 240 x 320 SPI TFT, four buttons; actual C renderer shown in browser simulator"],
 ["Control","Deterministic superheat PID, guarded startup/homing and protection framework"],
 ["Release status","Commissioning locked; product interfaces and profiles incomplete"]],[46*mm,124*mm]),
 Spacer(1,9*mm),P("Prepared from current workspace files and the provided parameter-master specification. Snapshot date: 10 October 2026.","Smallx"),PageBreak()]

story += [P("1. Product intent and safety boundary","H1x"),
 P("ARCTON EXV-100B is an industrial standalone electronic expansion valve controller for refrigeration. The design aims to compete functionally with Carel EVD Evolution and Danfoss controllers through repeatable commissioning, deterministic superheat control, useful diagnostics, traceable valve/refrigerant libraries, and reliable fault recovery."),
 P("Logical control and power path","H2x"),
 grid(["Path","Role"],[
 ["24 V input -> protection -> controller rail","Industrial supply input, protected 24 V bus and supply monitoring"],
 ["Protected supply -> TMC2209 -> bipolar EXV","Normal valve movement; two-phase open-loop stepper drive"],
 ["MCU -> STEP / DIR / ENABLE / PDN_UART","Timer/GPIO motion signals and single-wire driver configuration/status"],
 ["Suction pressure + refrigerant profile","Absolute pressure -> dew saturation temperature"],
 ["Suction PT1000 + saturation temperature","Actual superheat -> target comparison -> bounded PID -> EXV position command"],
 ["ARCTON EXV-BU backup energy -> backup driver -> EXV","Emergency closure path intended to operate without MCU execution"]],[64*mm,106*mm]),
 P("Open-loop position means commanded steps estimate valve position; no encoder or absolute position sensor exists. Power loss invalidates the position reference and restart must home the valve again."),
 P("Controller safety versus machine safety","H2x"),
 P("Controller functions include sensor diagnostics, MOP, LOP, LowSH, HighSH, driver fault handling, watchdog, software limits, fault handling, and startup re-homing. The refrigeration machine still requires independent high-pressure cutout, compressor protection, and application-specific interlocks. The safe valve position is selected for the machine/application."),
 P("Power decision to reconcile","H2x"),
 P("The hardware baseline says nominal 24 V external PSU and TMC2209 VM. Earlier requirement allowed 18-32 V input and explicitly required EXV POWER CONVERTER - TBD before TMC2209. The baseline notes a 29 V TMC2209 operating maximum. Freeze the connector range; if it can reach 32 V, do not feed VM directly."),
 P("The proposed external PSU is Multispan DPS24-2.5A, 24 VDC / 60 W. Board regulators are LMR33630ADDA for 5 V and TLV75533PDBVR for 3.3 V. These are design selections, not a validated power/thermal/EMC design.", "Calloutx"),PageBreak()]

story += [P("2. Architecture and application flow","H1x"),
 P("Software is split between portable C application logic in app/ and STM32 HAL/CubeMX code in Core/. Both call through a BSP API. The browser simulator links the same portable C application and renderer while replacing physical I/O with a simulated BSP."),
 grid(["Layer","Responsibilities","Status"],[
 ["Portable app","State sequence, sensor freshness, threshold protection, PID, open-loop motion, config, HMI, protocol and logging","Development implementation; incomplete product parameters"],
 ["Device protocols","TMC2209 UART framing/driver, MAX31865 RTD state machine, PT1000 conversion, W25Q128 SPI NOR","Portable drivers exist; board scheduling/calibration incomplete"],
 ["STM32 BSP","GPIO, TIM3 STEP pulse, USART3 primitives, SPI Flash, RTC, buttons, USB Host service, watchdog","Partial blocking primitives; analog/TFT/RS485 transports missing"],
 ["Simulator","Synthetic plant, sensors, UI dashboard, fault injection and test harness","Usable for software/control-state exploration, not hardware qualification"]],[31*mm,77*mm,62*mm]),
 P("Intended cooperative timing","H2x"),
 grid(["Cadence","Work","Constraint"],[
 ["10 ms","Motion completion and state update","Missed schedule latches timing fault; watchdog servicing depends on successful progress"],
 ["100 ms","Sensor service and HMI input","Source acquisition timestamp must be fresh"],
 ["500 ms","PID and guarded EXV position update","Bounded output and anti-windup"],
 ["Low priority","Trend/event Flash and service transports","Must not block control; scheduler binding incomplete"]],[27*mm,62*mm,81*mm]),
 P("Startup and recovery","H2x"),
 P("POWER UP -> SELF TEST -> COMMISSIONING REQUIRED if config/profile invalid -> SENSOR VALIDATION -> DRIVER INIT -> HOMING -> STANDBY / WAIT ENABLE -> STARTUP CONTROL -> NORMAL CONTROL. Power restore restarts validation and re-homing. Do not reuse open-loop valve position from before power interruption."),
 P("Control calculation","H2x"),
 P("Suction pressure + refrigerant P-T table -> dew saturation temperature. Saturation temperature + suction PT1000 -> actual superheat. Actual versus target -> PID -> limits/rate protection -> step position command -> TMC2209 -> bipolar EXV. Firmware is deterministic; no AI/ML logic."),
 P("One identified integration hazard","H2x"),
 P("The new HMI Target-SH save calls synchronous config_save_atomic() inside app_process(). The STM32 Flash callbacks can wait synchronously. Move persistence to a bounded asynchronous service, or otherwise prove timing/watchdog behavior before enabling this on the board."),PageBreak()]

story += [P("3. Hardware baseline and open electrical contract","H1x"),
 grid(["Subsystem","Working baseline","Open contract / qualification"],[
 ["Input/rails","230 VAC external Multispan DPS24-2.5A, 24 VDC/60 W; LMR33630ADDA -> 5 V -> TLV75533PDBVR -> 3.3 V","Protection details; 18-32 V range vs nominal 24 V; TMC VM conversion; inrush, thermal, surge/EMC"],
 ["MCU / driver","STM32F407VET6; TMC2209; STEP PB4/TIM3 CH1, DIR PB5, EN active-low PB6, DIAG PB7; USART3 PB10 PDN_UART","Sense resistor/current, UART turnaround, thermal/cable/transient tests"],
 ["Valve","Danfoss ETS 12C proposed bench reference: 600 full steps; baseline 600 mA RMS per phase","Exact order code, drive convention, direction, homing allowance/rate and application-safe position"],
 ["Pressure","5 V ratiometric Danfoss DST P110 family; ADC channels allocated","Exact range/order code, absolute/gauge reference, scaling, calibration, protection/filter"],
 ["RTD","Three MAX31865 channels, 3-wire PT1000; SPI3 mode 1, 2.625 MHz; 4.000 kohm reference target","Rref sourcing, probe/cable tolerance, fault detection and calibrated error budget"],
 ["Display","Winstar WF0200BSYAJDNN0 candidate, 2 inch, 240 x 320 ST7789-family","Exact revision, controller init, offsets, orientation, SPI rate and backlight"],
 ["Flash / RTC","W25Q128JV, 16 MiB SPI NOR; STM32 RTC, LSE/VBAT","Reserve sectors 0 and 4096 for config; journal from >=8192; verify part geometry and endurance"],
 ["I/O / comms","PD7..PD14 proposed inputs; PE8..PE13 outputs; protected RS485; USB-C service","Freeze polarity, isolation/protection, DE timing, USB device/host role and backup interface"],
 ["EXV-BU","External backup energy and hardware-triggered closure path intended","No qualified power/driver topology, energy sizing or arbitration implementation"]],[25*mm,67*mm,78*mm]),
 P("Pin labels and logic levels remain proposals until schematic review and bench validation. Firmware assumes protected DI active-high with pulldowns, and outputs boot low. Hardware must make those levels electrically valid and fail safe."),
 P("The display candidate temperature rating is not a controller temperature qualification. The sensor pressure span, accurate analog calibration, motor current, and safe position must be tied to a defined application.", "Calloutx"),PageBreak()]

story += [P("4. Source tree map","H1x"),
 grid(["Path","Purpose"],[
 ["Arcton EXV100B_Controller.ioc","CubeMX pin/peripheral setup; MCU STM32F407VET6."],
 ["Core/Src/main.c; Core/Src/arcton_bsp.c","Main loop and partial STM32 BSP integration. Board port intentionally reports self-test/commissioning/driver readiness false."],
 ["app/core/app.c, app/core/app.h","Cooperative app owner, sensor/protection/state sequence, PID/motion requests, snapshot."],
 ["app/state_machine/","Startup, wait-enable, normal, protection, fault and emergency transitions."],
 ["app/control/; app/protection/; app/exv/","PID; threshold protection; open-loop step motion, homing and reference invalidation."],
 ["app/sensors/; app/device_protocols/","Sensor freshness/pressure scaling; TMC2209, MAX31865 and W25Q128 protocols/drivers."],
 ["app/config/","Current dual-slot CRC/commit config record; currently small schema."],
 ["app/hmi/hmi.c; app/hmi/hmi_view.c","Button navigation and real 240x320 RGB565 scanline renderer."],
 ["app/communications/","Modbus RTU frame engine and read-only telemetry map; no production writable parameter integration."],
 ["app/logging/","Event queue and persistent Flash journal foundations; trend scheduler/export incomplete."],
 ["app/tests/","Portable C regressions and build_checks.ps1."],
 ["simulator/","Native SIL C app, browser dashboard, Node localhost server, build and UI test."],
 ["app/RELEASE_STATUS.md","Detailed source status dated 2026-09-16; earlier than latest HMI Target-SH edit."],
 ["app/IMPLEMENTATION_HANDOFF.md; app/HARDWARE_BASELINE_R1.md","Integration sequence, storage/Modbus map, selected hardware direction and open electrical contract."]],[69*mm,101*mm]),
 P("Use the docs inside app/. This workspace snapshot has no top-level project README or release-status document.", "Smallx"),PageBreak()]

story += [P("5. HMI and configuration state","H1x"),
 P("The browser TFT draws pixels emitted by hmi_build_view() and hmi_view_scanline() in the actual C firmware. Browser buttons pass to the native C input path with its debounce and repeat. The refrigeration dashboard plots synthetic plant ground truth; those values are not additional HMI pages or extra controller sensors."),
 grid(["Topic","Current behavior"],[
 ["Pages","Home, Superheat, EXV, Trends, Alarms, Refrigerant, Valve, Control, Diagnostics, System, Service (11 pages)."],
 ["Keys","UP/DOWN browse pages; BACK returns Home; OK advances page except on Control; 30 ms debounce; directional repeat; OK is one-shot."],
 ["Access","HMI defaults to Operator. Installer/Service/Factory tier must come from an authentication service. Production authentication has not been implemented."],
 ["Editable parameter","Target Superheat only: Installer tier, 0.1 K steps, 1.0-30.0 K code clamp, OK submits, BACK cancels; writes allowed only STANDBY or WAIT_ENABLE."],
 ["Persistence","Accepted target is committed via existing dual-sector external Flash record then reloaded."],
 ["Incomplete","Other parameters, full master-list menus, installer login, commissioning/service UX, TFT trend plots/history, actual panel transport."]],[42*mm,128*mm]),
 P("The master parameter list has 32 groups spanning refrigerant, SH/PID/adaptive control/autotuning, valve/driver, startup, protections, sensor calibration/fault actions, compressor/machine interface, alarms/logging, Modbus, USB, HMI, commissioning, calibration, configuration, access, identity and system. It explicitly leaves defaults, ranges, units, access rights and register types to be frozen later. Do not invent these to create fake edit screens."),
 P("Code access tier is not authentication. The simulator dropdown injects a test tier so the firmware UI can be exercised; it must not be confused with a production login/security mechanism."),
 P("Safe-stop save is still a timing risk because it can block inside the app. Complete bounded asynchronous persistence and power-loss tests before enabling on real hardware.", "Calloutx"),PageBreak()]

story += [P("6. Browser simulator and test results","H1x"),
 P("Double-click the project root START_SIMULATOR.bat. The local Node server binds to 127.0.0.1:8766 and opens the browser. Use one live dashboard at a time: one persistent native simulation process is shared. Mouse/touch buttons and keyboard arrows/Enter/Escape drive the actual C HMI."),
 grid(["Control","Effect"],[
 ["Reset; Pause; Step 100 ms","Fresh synthetic app+config state; pause/resume; manually advance simulation."],
 ["Thermal load slider","Change synthetic plant load 0-100%."],
 ["Compressor; Remote enable","Inject machine input states to controller sequence; compressor is only a controller input to the approximate plant."],
 ["Sensors healthy; Driver healthy","Inject sensor invalidity and driver fault."],
 ["24 V present","Power loss stops simulated app, blanks firmware display and runs backup model; restore reboots and requires reference again."],
 ["Simulator auth tier","Operator/Installer/Service/Factory test injection only."],
 ["Regression scenarios","Runs normal, load-step, sensor-fault, driver-fault and power-cycle SIL tests."]],[48*mm,122*mm]),
 P("Model limitations","H2x"),
 P("Plant uses synthetic P-T data, a synthetic 600-step valve profile, simple first-order pressure/superheat dynamics, and deterministic sensor noise. It is useful for testing firmware logic, button behavior, and recovery flows. It is not a thermodynamic solver, licensed refrigerant data, approved valve profile, refrigeration-performance proof, or controller safety qualification."),
 P("Latest observed simulator results","H2x"),
 grid(["Scenario","Observed result"],[
 ["normal","PASS - NORMAL; SH 5.98 K; valve 515/600"],
 ["load-step","PASS - NORMAL; SH 6.01 K; valve 569/600"],
 ["sensor-fault","PASS - FAULT; valve 0/600"],
 ["driver-fault","PASS - recovered NORMAL; SH 6.22 K; valve 510/600"],
 ["power-cycle","PASS - NORMAL after re-home; SH 6.10 K; valve 515/600"],
 ["HMI test","PASS - actual RGB565 frames, 11 pages, buttons/debounce/repeat, target edit/save/cancel, power/backup/re-home and injected faults"]],[40*mm,130*mm]),
 P("The PASS labels are limited to the implemented synthetic simulator acceptance criteria.", "Calloutx"),PageBreak()]

story += [P("7. Build evidence and current limits","H1x"),
 P("Portable C simulator build is strict C11 with warnings-as-errors. Latest observed simulator build and acceptance scenarios passed. The dedicated UI test passed the native firmware frame/interaction checks. Historical app status also reports host regressions across PID direction, motion, state recovery, sensor freshness, driver protocol, RTD, Modbus framing, pressure scaling and simulated Flash persistence."),
 P("Important CubeIDE caveat","H2x"),
 P("A CubeIDE headless clean-build was attempted after the latest HMI source changes, but returned: No Project matched 'Arcton EXV100B_Controller/Release'. Skipping. Therefore a fresh target Release build of the newest HMI/config sources has not been confirmed. Existing ELF/BIN/HEX files in Release are dated 16 September 2026 and predate the latest Target-SH editor. They do not prove the current source builds."),
 P("The older app/RELEASE_STATUS.md states that the complete CubeIDE Debug and Release project linked with zero errors/warnings at that earlier date. Distinguish that historical claim from the failed current build selection and from the successful host/simulator builds."),
 grid(["What is evidenced","What remains unevidenced"],[
 ["Portable C compiles and SIL state/control regressions pass.","Fresh current CubeIDE target build after recent HMI/config edits."],
 ["C renderer output and four-button HMI navigation/edit path pass simulated tests.","Physical TFT rendering, controller init sequence, touch/UI hardware (non-touch), key electrical behavior."],
 ["Model can exercise simulated sensor/driver/power events.","Real sensor accuracy/faults, driver current and timing, valve motion/position, backup close."],
 ["State logic has power loss/re-home scenarios.","Brownout, actual backup energy, safe close under machine load, independent cutouts, refrigeration envelope."],
 ["External Flash journal/config software has simulated persistence tests.","Actual Flash latency/endurance, asynchronous scheduling, RTC validity, EMI and supply transients."]],[83*mm,87*mm]),
 P("No hardware or refrigeration test has been done. Do not flash the commissioning-locked image to control a live refrigeration system.", "Calloutx"),PageBreak()]

story += [P("8. Highest-priority gaps","H1x"),
 grid(["Priority","Gap / risk","Next concrete work"],[
 ["P0","18-32 V connector range versus TMC2209 29 V maximum; direct 24 V schematic path is ambiguous.","Freeze real input range; add protected/regulator VM stage if worst case exceeds driver limit."],
 ["P0","No released refrigerant P-T tables or validated valve register/current profiles; simulator uses ID 9001 fixtures.","Select traceable/licensed dataset and actual valve/profile. Specify pressure basis, bounds, blend dew/bubble data, units and CRC."],
 ["P0","Board port has no calibrated pressure/RTD acquisition; cache remains invalid; driver not initialized; commissioning false by design.","Implement ADC and 3 MAX31865 acquisition/fault timestamps; async TMC configuration/health and self-test; preserve EN disabled until verified."],
 ["P0","Backup energy and independent closure power/driver path is conceptual.","Design and bench-prove hardware trigger, energy reserve, arbitration and application-safe endpoint."],
 ["P0","Target-SH save is synchronous in app_process and actual auth is absent.","Move storage to bounded async service; test power-fail commit. Define genuine Installer/Service authentication before production UI writes."],
 ["P1","TFT driver transport is no-op; HMI is text-only/basic, not the product concept design.","Freeze panel revision/init; implement SPI scanline transfer; design menu hierarchy and complete testable pages."],
 ["P1","RS485 BSP process is no-op; Modbus currently read-only.","Bind RS485 RX/TX/DE with fault handling and freeze versioned, authorized parameter map."],
 ["P1","USB-C configuration/update role unclear; CubeMX currently uses USB Host MSC.","Decide USB-C device/service architecture; implement recovery-safe signed update and config/log transactions."],
 ["P1","Trend scheduling/export, logging/time-validity and storage service incomplete.","Bounded async Flash journal/trends, RTC validity policy, export, wear and power-loss tests."],
 ["P2","Pin, analog, safety thresholds and product envelope are not frozen.","Schematic review, interface-control doc, quantified acceptance limits, hardware and refrigeration test campaign."]],[19*mm,66*mm,85*mm]),
 P("Keep the commissioning lock intact. Do not set board readiness flags true merely to make the valve move.", "Calloutx"),PageBreak()]

story += [P("9. Recommended continuation plan","H1x"),
 grid(["Step","Work package","Exit evidence"],[
 ["1","Inspect source and perform fresh CubeIDE Debug/Release builds from current project; resolve project-selection/build issues.","Build logs from current files; clean outputs dated after latest source; no compiler warnings."],
 ["2","Freeze electrical contract: connector range/VM, panel, pressure range/reference, RTD reference, flash geometry, protected I/O, RS485, USB and EXV-BU.","Approved interface/control document and schematic review."],
 ["3","Create full parameter schema: ID, type, unit, default, min/max, role, persistence, cross-validation, versioning and Modbus policy.","Reviewed parameter-master revision with no TBD safety-critical values."],
 ["4","Implement true authentication, UI transactions, bounded async persistence, calibration and migration.","Automated access/edit/cancel/corrupt flash/power interruption/timing tests."],
 ["5","Complete physical services: pressure ADC, 3 RTD channels, verified asynchronous TMC, TFT, RS485 and external Flash scheduler.","Bench reports, scope traces, calibration/error budget and latency evidence."],
 ["6","Release traceable refrigerant and valve profiles for one defined first application.","Data source/revision/checksum, interpolation tests, actual motor direction/current/homing and safe-position approval."],
 ["7","Build guided commissioning, alarm detail, trends, service and diagnostics UI.","Physical display test, usability review and fault/state UI coverage."],
 ["8","Qualify EXV-BU and machine safety boundaries, update recovery and refrigeration performance.","Brownout/restart/backup-close and cutout tests; declared operating-envelope and compliance evidence."]],[12*mm,82*mm,76*mm]),
 P("First rig direction in the hardware baseline: one evaporator DX cooling/chiller application. Reversing heat pump, defrost and other applications need separate behavior and validation. Never claim universal valve/refrigerant compatibility without evidence."),
 P("Physical safety devices remain separate from controller software: high-pressure cutout, compressor protection and application-specific interlocks are mandatory system elements."),PageBreak()]

story += [P("10. Handoff prompt for another AI","H1x"),
 P("Copy this into the next AI session and provide the project folder with this PDF:","Bodyx"),
 P("Continue the ITHERIS Technologies ARCTON EXV-100B embedded-controller project. Read this handoff report and inspect the current source tree before editing. The STM32F407VET6, TMC2209, portable C application and browser simulator are development work, not production firmware. Preserve the commissioning locks. First reconcile the nominal 24 V supply with the earlier 18-32 V input requirement and TMC2209 VM maximum, then make a fresh CubeIDE build of current source. Do not invent valve or refrigerant profiles. The 32-group parameter master does not freeze defaults, ranges, units or access permissions. The current HMI has only Installer-gated Target Superheat editing; its persistence is synchronous inside app_process and needs bounded asynchronous scheduling before board use or more writable fields. Use synthetic SIL PASS only as logic evidence, never as hardware or refrigeration qualification. Keep independent machine safety and backup closure hardware independent. Make requested changes, verify them at the right level, and update status honestly.", "CodeX"),
 P("Workspace and project","H2x"),
 P("Workspace root:<br/><font name='Courier'>C:\\Users\\Ayush Narkhede\\Documents\\Codex\\2026-08-25\\create-an-accurate-engineering-block-diagram</font><br/><br/>Project folder: <font name='Courier'>Arcton EXV100B_Controller</font><br/>Simulator: <font name='Courier'>http://127.0.0.1:8766</font><br/>Launcher: project-root <font name='Courier'>START_SIMULATOR.bat</font>","Bodyx"),
 P("Portable application checks (PowerShell from workspace root)","H2x"),
 P("&amp; '.\\Arcton EXV100B_Controller\\app\\tests\\build_checks.ps1' -ZigCompiler (Resolve-Path '.\\work\\toolchains\\zig-0.13.0\\zig-windows-x86_64-0.13.0\\zig.exe').Path","CodeX"),
 P("Simulator and firmware HMI integration checks","H2x"),
 P("&amp; '.\\Arcton EXV100B_Controller\\simulator\\build_simulator.ps1' -RunTests<br/>&amp; 'C:\\Users\\Ayush Narkhede\\.cache\\codex-runtimes\\codex-primary-runtime\\dependencies\\node\\bin\\node.exe' '.\\Arcton EXV100B_Controller\\simulator\\test_firmware_ui.js'","CodeX"),
 P("Authoritative files to read first: app/RELEASE_STATUS.md, app/HARDWARE_BASELINE_R1.md, app/IMPLEMENTATION_HANDOFF.md, app/core/app.c, app/hmi/, app/config/, Core/Src/arcton_bsp.c, simulator/README.md and the parameter-master PDF. Historical conversation summaries and old commissioning-locked binaries are secondary to current source.", "Calloutx"),PageBreak()]

story += [P("Appendix. Source authority and interpretation","H1x"),
 P("Documents/source reviewed","H2x"),
 P("Project sources examined: app/RELEASE_STATUS.md, app/IMPLEMENTATION_HANDOFF.md, app/HARDWARE_BASELINE_R1.md, app/README.md, current app/core/HMI/config/communication code, Core/Src/arcton_bsp.c, simulator code and test instructions."),
 P("Parameter source","H2x"),
 P("ARCTON EXV-100B Final Parameter Master List v1.1 defines 32 proposed groups. It says detailed defaults, ranges, units, access rights and register types must be finalized after the algorithm/HMI contract. This is why the report describes broad parameter coverage as unfinished and only identifies the code-backed Target-SH edit path."),
 P("Instruction/data distinction","H2x"),
 P("Design statements from reference documents are treated as engineering requirements or source claims, not as permission to bypass safety. The simulator contains synthetic test profiles. The older release status contains historical build claims. This report explicitly separates both from current source and latest observed build results."),
 P("Latest software evidence","H2x"),
 P("Five simulator cases passed: normal, load-step, sensor-fault, driver-fault, power-cycle. HMI test passed for actual C-rendered RGB565 frames, eleven pages, four-button input/debounce/repeat, Installer-gated target save/cancel, power blanking, backup-close model, re-homing and fault injection. Current CubeIDE target build did not run because its headless command did not match the project target. No physical validation was run."),
 P("This report is a continuation aid. The next AI must still inspect repository files before edits and must keep hardware/refrigeration qualification claims within the evidence.", "Calloutx")]

doc=SimpleDocTemplate(str(OUT),pagesize=A4,rightMargin=20*mm,leftMargin=20*mm,topMargin=17*mm,bottomMargin=21*mm,
 title="ARCTON EXV-100B Project Handoff Report",author="ITHERIS Technologies Engineering",
 subject="Embedded controller project continuation handoff")
doc.build(story,onFirstPage=footer,onLaterPages=footer)
print(OUT)
