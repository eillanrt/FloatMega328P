#!/usr/bin/env python

import argparse
import math
import random
import struct
import time

from serial import Serial


COMMAND_SIZE = 17
RESPONSE_SIZE = 9
OPERATIONS = (0, 1, 2, 3)
OPERATION_NAMES = ("ADD", "SUB", "MUL", "DIV")


def bits_to_float(value):
    return struct.unpack(">d", struct.pack(">Q", value))[0]


def float_to_bits(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def is_unsupported(value):
    return ((value >> 52) & 0x7FF) == 0x7FF


def is_bin_unsupported(value):
    exponent = (value >> 52) & 0x7FF
    fraction = value & ((1 << 52) - 1)
    return exponent == 0x7FF or (exponent == 0 and fraction != 0)


def is_zero(value):
    return (value & ((1 << 63) - 1)) == 0


def bin_for_transaction(operand_a, operand_b, op_code):
    unsupported_a = is_bin_unsupported(operand_a)
    unsupported_b = is_bin_unsupported(operand_b)
    if unsupported_a and unsupported_b:
        return 4
    if unsupported_a:
        return 2
    if unsupported_b:
        return 3
    if op_code == 3 and is_zero(operand_b):
        return 5
    return 1


def expected_response(operand_a, operand_b, op_code):
    if is_unsupported(operand_a) or is_unsupported(operand_b):
        return 0, 0x04

    exponent_a = (operand_a >> 52) & 0x7FF
    exponent_b = (operand_b >> 52) & 0x7FF
    is_zero_a = exponent_a == 0
    is_zero_b = exponent_b == 0

    if op_code == 3 and is_zero_b:
        return 0, 0x0C

    value_a = bits_to_float((operand_a & (1 << 63)) if is_zero_a else operand_a)
    value_b = bits_to_float((operand_b & (1 << 63)) if is_zero_b else operand_b)

    if op_code == 0:
        value = value_a + value_b
    elif op_code == 1:
        value = value_a - value_b
    elif op_code == 2:
        value = value_a * value_b
    else:
        value = value_a / value_b

    result = float_to_bits(value)
    result_exponent = (result >> 52) & 0x7FF

    if math.isinf(value):
        return result, 0x02

    underflow_mask = not is_zero_a and not is_zero_b
    exact_cancellation = value == 0.0 and op_code in (0, 1)
    if underflow_mask and not exact_cancellation and result_exponent == 0:
        return 0, 0x01

    return result, 0


def random_operand(rng, include_unsupported):
    choice = rng.random()
    if choice < 0.08:
        return 0
    if include_unsupported and choice < 0.12:
        return (rng.getrandbits(1) << 63) | (0x7FF << 52) | rng.getrandbits(52)
    if include_unsupported and choice < 0.16:
        return (rng.getrandbits(1) << 63) | rng.getrandbits(52)

    exponent = rng.randint(1, 0x7FE)
    fraction = rng.getrandbits(52)
    sign = rng.getrandbits(1) << 63
    return sign | (exponent << 52) | fraction


def read_response(ser):
    response = ser.read(RESPONSE_SIZE)
    if len(response) != RESPONSE_SIZE:
        raise RuntimeError(
            f"incomplete response: received {len(response)} of {RESPONSE_SIZE} bytes"
        )
    result, status = struct.unpack(">QB", response)
    return result, status


def parse_args():
    parser = argparse.ArgumentParser(description="Randomized FloatMega328P UART scoreboard")
    parser.add_argument("--port", default="COM9", help="UART port (default: COM9)")
    parser.add_argument("--baud", type=int, default=115200, help="UART baud rate")
    parser.add_argument("--timeout", type=float, default=2.0, help="UART read timeout in seconds")
    parser.add_argument(
        "--startup-delay",
        type=float,
        default=2.0,
        help="seconds to wait after opening the port for the AVR to leave the bootloader",
    )
    parser.add_argument("--count", type=int, default=1000, help="number of transactions")
    parser.add_argument("--seed", type=int, default=None, help="random seed for reproducibility")
    parser.add_argument(
        "--no-unsupported",
        action="store_true",
        help="generate only finite, non-special operands",
    )
    return parser.parse_args()


def main():
    args = parse_args()
    if args.count < 1:
        raise ValueError("--count must be at least 1")
    seed = args.seed if args.seed is not None else random.SystemRandom().randrange(2**32)
    rng = random.Random(seed)
    passed = 0
    failed = 0
    failed_tests = []
    bin_counts = [0] * 6

    print(f"Transactions: {args.count}")
    print(f"Seed: {seed}")
    print(f"Opening serial port {args.port} at {args.baud} baud...")

    with Serial(args.port, args.baud, timeout=args.timeout) as ser:
        time.sleep(args.startup_delay)
        ser.reset_input_buffer()

        for index in range(1, args.count + 1):
            op_code = rng.choice(OPERATIONS)
            operand_a = random_operand(rng, not args.no_unsupported)
            operand_b = random_operand(rng, not args.no_unsupported)
            bin_counts[bin_for_transaction(operand_a, operand_b, op_code)] += 1
            expected_result, expected_status = expected_response(
                operand_a, operand_b, op_code
            )
            command = struct.pack(">BQQ", op_code, operand_a, operand_b)
            if len(command) != COMMAND_SIZE:
                raise RuntimeError("command packet has an unexpected size")

            ser.write(command)
            ser.flush()

            actual_result, actual_status = read_response(ser)

            if (actual_result, actual_status) == (expected_result, expected_status):
                passed += 1
                outcome = "PASS"
            else:
                failed += 1
                outcome = "FAIL"
                failed_tests.append(
                    (
                        index,
                        op_code,
                        operand_a,
                        operand_b,
                        actual_result,
                        actual_status,
                        expected_result,
                        expected_status,
                    )
                )

            print(
                f"[{index:04d}] {OPERATION_NAMES[op_code]} "
                f"A=0x{operand_a:016X} B=0x{operand_b:016X} "
                f"RESULT=0x{actual_result:016X}/0x{actual_status:02X} "
                f"EXPECTED=0x{expected_result:016X}/0x{expected_status:02X} "
                f"{outcome}"
            )

    print("\n\n=== FloatMega328P Randomized Scoreboard ===")
    if failed == 0:
        print(r"""
 _____ _____ ____ _____   ____   _    ____ ____
|_   _| ____/ ___|_   _|  |  _ \ / \  / ___/ ___|
  | | |  _| \___ \ | |    | |_) / _ \ \___ \___ \
  | | | |___ ___) || |    |  __/ ___ \ ___) |__) |
  |_| |_____|____/ |_|    |_| /_/   \_\____/____/
""")
    else:
        print(r"""
 _____ _____ ____ _____   _____ _    ___ _
|_   _| ____/ ___|_   _|  |  ___/ \  |_ _| |
  | | |  _| \___ \ | |    | |_ / _ \  | || |
  | | | |___ ___) || |    |  _/ ___ \ | || |___
  |_| |_____|____/ |_|    |_|/_/   \_\___|_____|
""")

    print("Regression Summary")
    print(f"Total: {passed + failed}")
    print(f"Passed: {passed}")
    print(f"Failed: {failed}")
    if failed_tests:
        print("Failed Tests")
        for (
            index,
            op_code,
            operand_a,
            operand_b,
            actual_result,
            actual_status,
            expected_result,
            expected_status,
        ) in failed_tests:
            print(
                f"[{index:04d}] {OPERATION_NAMES[op_code]} "
                f"A=0x{operand_a:016X} B=0x{operand_b:016X} "
                f"RESULT=0x{actual_result:016X}/0x{actual_status:02X} "
                f"EXPECTED=0x{expected_result:016X}/0x{expected_status:02X}"
            )
    print("\nBin Summary")
    print(f"Bin 1: (normal operands): {bin_counts[1]}")
    print(f"Bin 2: (operand A unsupported): {bin_counts[2]}")
    print(f"Bin 3: (operand B unsupported): {bin_counts[3]}")
    print(f"Bin 4: (both operands unsupported): {bin_counts[4]}")
    print(f"Bin 5: (division by zero): {bin_counts[5]}")
    raise SystemExit(1 if failed else 0)


if __name__ == "__main__":
    main()