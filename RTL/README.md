# FloatMega328P FPGA RTL

This directory contains the synthesizable RTL for the FPGA coprocessor.

## Top level

`floatmega328p_top.sv` instantiates the reset controller, packet assembler,
input/output FIFOs, arithmetic datapaths, traffic-control state machine, and
SPI result transmitter.

The top level exposes:

| Signal | Direction | Description |
| --- | --- | --- |
| `spi_cs`, `spi_sclk`, `spi_mosi` | Input | SPI mode-0 command interface |
| `spi_miso` | Output | Status/result interface |
| `HS_to_FPGA` | Input | Pulsed batch execute request |
| `HS_to_MCU` | Output | Latched batch result-ready level |
| `FPGA_IS_READY` | Output | FPGA synchronized-reset-ready level |

## Interface data

- A command frame is 136 bits: 8-bit opcode, 64-bit operand A, 64-bit operand B.
- Only the low two opcode bits select ADD, SUB, MUL, or DIV.
- A result frame is 72 bits: 8-bit status, 64-bit result.
- Both input and output FIFOs hold 64 entries.
- The host currently permits batches of 1 to 50 operations.

## Module map

| File | Purpose |
| --- | --- |
| `floatmega328p_top.sv` | Top-level integration and batch state machine |
| `reset_controller.sv` | Debounced, stretched active-low reset |
| `packet_assembler_rx.sv` | Synchronizes SPI receive signals and assembles 136-bit packets |
| `fifo_buffer_64.sv` | Parameterized synchronous-FIFO-style input/output storage |
| `fp64_addsub_datapath.sv` | Pipelined FP64 add/subtract datapath |
| `FP64AddFlopoco.vhd` | FloPoCo arithmetic primitive used by add/subtract |
| `fp64_muldiv_core.sv` | Shared multiplier/divider arithmetic core |
| `fp64_muldiv_datapath.sv` | Iterative FP64 multiply/divide control and flags |
| `fp64_mant_multiplier.sv` | Mantissa multiplication support |
| `spi_slave_tx.sv` | Synchronizes SPI output and pops the result FIFO |

## Batch behavior

The host sends complete 136-bit packets. Each rising chip-select edge inserts
one packet into the input FIFO. After `HS_to_FPGA` is pulsed, the state machine
processes packets in FIFO order, submits their results to the output FIFO, and
asserts `HS_to_MCU` after the batch finishes.

The host reads each 72-bit result with a separate chip-select transaction.
`HS_to_MCU` remains HIGH until the output FIFO is empty after the final result
transfer.