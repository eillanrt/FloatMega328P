# Verification Strategy

This directory documents the verification approach for the FloatMega328P accelerator.

## Scoreboard-Based Verification on ATmega328P

Since external simulation tools (ModelSim, cocotb) are not available, verification is performed directly on the ATmega328P using a scoreboard approach.

### Architecture

The scoreboard runs on the same ATmega328P that controls the FPGA:

```
┌──────────────┐                      ┌──────────────┐
│  ATmega328P  │◄─────── SPI ────────►│    FPGA      │
│              │                      │              │
│  Scoreboard  │                      │  Arithmetic  │
│  + Reference │                      │   Datapath   │
│    Model     │                      │              │
└──────────────┘                      └──────────────┘
       │
       │ UART (results)
       ▼
   Terminal/Host
```

### Reference Model: Reduced IEEE 754

The verification reference model implements a **reduced IEEE 754 model** that matches the FPGA design constraints:

- **Flush-To-Zero (FTZ)**: Subnormal inputs and outputs are treated as zero
- **Round-to-nearest**: Only ties-to-even rounding is supported
- **Simplified overflow/underflow**: Follows the FPGA behavior, not full IEEE 754

This is critical because standard C++ `double` cannot be used as the golden reference—it supports full IEEE 754 with subnormals, which will cause false failures on any edge case.

### Test Vectors

The scoreboard includes test cases covering:

| Category | Examples |
|---|---|
| **Basic arithmetic** | 1.0 + 2.0, 5.0 - 3.0, 1.0 × 2.0, 5.0 ÷ 2.0 |
| **Signed zero** | -0 + 0, -0 × anything |
| **Subnormal inputs** | Flush-to-zero behavior validation |
| **Divide by zero** | 1.0 ÷ 0.0 → ±Inf |
| **Large magnitudes** | Potential overflow cases |
| **Negative numbers** | Full sign handling |

### Running the Scoreboard

1. **Compile** the ATmega328P firmware (which includes the scoreboard):
   ```bash
   cd ATmega328P
   make
   ```

2. **Flash** to the ATmega328P via UART/ISP programmer.

3. **Monitor UART output** at 115200 baud to see scoreboard results:
   ```
   ========================================
   FloatMega328P Scoreboard Verification
   ========================================
   
   [PASS] 1.0 + 2.0 = 3.0
   [PASS] 5.0 - 3.0 = 2.0
   [FAIL] 1.0 * 2.0 = 2.0
          FPGA: 0x4000000000000000
          SW:   0x3FFFFFFFFFFFFFFF
   ...
   
   ========================================
   Scoreboard Results:
   PASS: 11 | FAIL: 0
   ========================================
   ```

### Test Results Interpretation

- **[PASS]**: FPGA result matches reference model (bit-for-bit)
- **[FAIL]**: Mismatch detected—indicates FPGA implementation error or reference model bug
- **Hex dumps**: Both FPGA and software results are printed on failure for detailed inspection

### Extending the Test Suite

Add new test cases to the `test_cases[]` array in [ATmega328P/main.cpp](../ATmega328P/main.cpp):

```cpp
{
    0x3FF0000000000000ULL,  // operand A (1.0)
    0x4000000000000000ULL,  // operand B (2.0)
    0,                       // opcode (0=ADD, 1=SUB, 2=MUL, 3=DIV)
    "description of test"    // label
},
```

### Constraints & Limitations

- **No subnormal support**: Subnormals are flushed to zero, matching FPGA constraints
- **Limited rounding modes**: Only round-to-nearest, ties-to-even
- **No NaN propagation**: Edge cases are handled with documented fallbacks
- **Sequential testing**: Tests run one at a time with UART output delays

## Randomized UART Scoreboard

For host-driven randomized verification, flash the binary UART bridge:

```bash
cd ATmega328P
make compile-rand-scoreboard
make run-rand-scoreboard
```

Then run the Python oracle manually from the repository root. The default port
is `COM3`; pass `--port` for the port used by the board:

```bash
python verification/rand_scoreboard.py --port COM3 --count 1000 --seed 12345
```

The Python process generates each transaction, sends the 17-byte command
`[opcode][operand A][operand B]`, receives the 9-byte response
`[result][status]`, and compares it with its reduced binary64 reference model.
Use `--seed` to reproduce a failing run. `--no-unsupported` restricts random
operands to finite, non-special values.
