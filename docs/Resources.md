# Project Resources

This page collects the external documents needed to build, connect, and understand
the FloatMega328P hardware. Use it together with the project overview and
specification:

- [Project overview](../README.md) - explains the overall system, including the
  ATmega328P-to-FPGA data flow and the purpose of the floating-point accelerator.
- [Project specification](./FloatMega328P_specs.md) - describes the expected
  arithmetic behavior, communication interface, and verification goals.

The links below are grouped by the task they support. Datasheets should be treated
as the authoritative source for electrical limits, pin functions, and timing
requirements.

## Hardware design files

These files describe the custom hardware and are useful when assembling or
inspecting the board.

- [System schematic (PDF)](https://cdn.eillanrt.com/projects/Schematic_FloatMega328P_System_2026.pdf)
  - shows how the ATmega328P, FPGA, SPI signals, power rails, level shifters,
  and other components are connected.
- [PCB Gerber files (ZIP)](https://cdn.eillanrt.com/projects/Gerber_FloatMega328P_PCB_FloatMega328P_2026.zip)
  - manufacturing files for the printed circuit board. Gerber files are normally
  used by a PCB manufacturer to fabricate the board; they are not a substitute
  for the schematic when checking signal connections.

## Voltage-level translation

The ATmega328P side operates at 5 V, while the FPGA interface operates at 3.3 V.
The level-shifting components protect the FPGA and translate the SPI signals
between these voltage domains.

- [SN74LVC245A datasheet](https://www.ti.com/lit/ds/symlink/sn74lvc245a.pdf)
  - reference for the 8-bit transceiver used for fixed-direction level shifting.
  Check this document for supply-voltage limits, direction control, output
  drive, propagation delay, and enable behavior.
- [SN74AHCT125 datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf)
  - reference for the AHCT buffer family and its 5 V-compatible input behavior.
  Consult the datasheet before using this part in place of the selected
  SN74LVC245A-based arrangement.

For this design, SPI is bidirectional at the protocol level but each physical
wire has one direction: SCK, MOSI, and chip select travel toward the FPGA, while
MISO travels toward the ATmega328P. This is why fixed-direction buffers are
preferred over auto-sensing level translators for the clocked SPI signals.

## Reset circuit

- [Nexperia BAT54C product page](https://www.nexperia.com/product/BAT54C.html)
  - reference for the BAT54C dual Schottky diode in an SOT23 surface-mount
  package. In this project, the BAT54C is part of the reset mechanism shared by
  the FPGA and the Arduino Nano's ATmega328P.

The FPGA and Nano reset pins are both pulled up during normal operation, so they
remain inactive until the reset circuit drives them to the active-low reset
state. The BAT54C helps combine or isolate reset-control signals so that the
reset mechanism can operate correctly for both devices. Refer to the
[system schematic](https://cdn.eillanrt.com/projects/Schematic_FloatMega328P_System_2026.pdf)
for the exact diode connections and reset-signal routing.

The rest of the circuitry can still operate without the BAT54C installed, but
the hardware reset mechanism will not be available. The BAT54C is therefore
important for reset functionality even though it is not required for the normal
SPI communication or floating-point datapath to operate.

> **Important: Pressing the reset button while a Python verification script is
> running is highly discouraged.** The reset restarts both the FPGA and the
> Arduino, but it does not restart the Python process. Any command or result in
> progress is lost, and the script can become out of sync with the hardware.
> This can produce incomplete-response errors, timeouts, or invalid test
> results. Stop the script before pressing reset, then release the button and
> start a new verification run only after both devices have initialized.

When assembling the board, verify the BAT54C diode configuration, pinout,
forward-voltage characteristics, and SOT23 package orientation against the
manufacturer's documentation. The BAT54C is a reset-circuit component; it is
not a replacement for the SN74LVC245A level shifter.

## ATmega328P / Arduino Nano

- [Arduino Nano (ATmega328P) pinout reference](https://www.flywing-tech.com/blog/arduino-nano-pinout-explained-power-pins-and-practical-examples/)
  - convenient reference for locating the Nano's SPI, UART, power, and general
  I/O pins. Confirm the final pin assignments against the project schematic and
  the specific board revision being used.

The Nano pinout reference is useful during wiring and debugging, but it does not
define the project's SPI packet format. For packet structure, handshaking, and
byte ordering, use the project documentation and RTL implementation.

## FPGA development board

- [QMTECH Cyclone 10 10CL025 user manual](https://github.com/ChinaQMTECH/QMTECH_Cyclone10_10CL006_025/blob/master/10CL025YU256/QMTECH_Cyclone10_10CL025_User_Manual(CoreBoard)-V01.pdf)
  - board-specific information for the Cyclone 10 FPGA development board,
  including pin assignments, power requirements, clock resources, configuration,
  and expansion connectors.

Use the board manual together with the schematic when assigning FPGA pins. The
manual describes the development board, while the schematic describes how this
project connects that board to the ATmega328P and supporting circuitry.

## Quick reference

| Resource | Primary use |
| --- | --- |
| System schematic | Verify component connections and signal routing |
| PCB Gerber archive | Manufacture the custom PCB |
| SN74LVC245A datasheet | Check the selected SPI level-shifter behavior |
| SN74AHCT125 datasheet | Compare or evaluate AHCT buffer options |
| BAT54C product page | Check the dual Schottky diode and SOT23 package |
| Arduino Nano pinout | Locate ATmega328P-side pins during wiring |
| QMTECH Cyclone 10 manual | Configure and connect the FPGA development board |