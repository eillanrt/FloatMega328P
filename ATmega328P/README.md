# ATmega328P Directory

This directory contains the firmware for the ATmega328P microcontroller, which acts as the master device in the FloatMega328P system.

Its main purpose is to:
- initialize the MCU hardware
- configure SPI communication
- send floating-point operands and opcodes to the FPGA
- receive computed results back from the FPGA
- provide a simple test environment for validating the coprocessor

The firmware in this folder is responsible for the software-side control logic of the system. It communicates with the FPGA over SPI and serves as the interface between the host microcontroller and the floating-point accelerator.

The main files here include:
- `main.cpp` for the test transaction flow
- `FloatMega328P/` for the custom AVR library
- `SPI/` for SPI master functions
- `UART/` for debug output

This directory is the software side of the project and is used to drive and validate the FPGA accelerator.