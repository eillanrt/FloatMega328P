# RTL Directory

This directory contains the hardware design files for the FloatMega328P FPGA coprocessor.

Its main purpose is to implement the actual floating-point accelerator logic that runs on the FPGA, including:
- SPI slave interface logic
- control and handshaking FSM
- operand capture and result transmission
- floating-point datapath for add, subtract, multiply, and divide
- pipeline and timing-related hardware structures

This is the hardware side of the project. The RTL here is where the FPGA performs the arithmetic operations requested by the ATmega328P.

The folder is organized to keep the design modular, with subdirectories for:
- top-level integration
- floating-point datapath modules
- reusable arithmetic units
- system-level RTL organization

The design in this directory is intended to support the communication protocol and acceleration logic described in the project documentation.