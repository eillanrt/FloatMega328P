#!/usr/bin/env python3
"""Layperson-friendly calculator for the FloatMega328P UART demo."""

import argparse
import math
import struct
import threading
import tkinter as tk
from tkinter import font as tkfont
from tkinter import messagebox, ttk


COMMAND_FORMAT = ">BQQ"
RESPONSE_FORMAT = ">QB"
COMMAND_SIZE = struct.calcsize(COMMAND_FORMAT)
RESPONSE_SIZE = struct.calcsize(RESPONSE_FORMAT)
DEFAULT_BAUD = 115200
OPERATIONS = {
    "+": (0, "addition"),
    "-": (1, "subtraction"),
    "*": (2, "multiplication"),
    "/": (3, "division"),
}
STATUS_MESSAGES = {
    0x01: "The result underflowed and was flushed toward zero.",
    0x02: "The result overflowed.",
    0x04: "The FPGA does not support one of these values.",
    0x08: "Division by zero is not supported.",
    0xFF: "The FPGA did not respond before the timeout.",
}
SPECIAL_VALUES = {
    "+0": "0.0",
    "-0": "-0.0",
    "+Inf": "inf",
    "-Inf": "-inf",
    "NaN": "nan",
    "Subnormal": "5e-324",
}
CONSTANTS = {
    "\u03c0": math.pi,
    "e": math.e,
    "\u03c4": math.tau,
    "\u03c6": (1 + math.sqrt(5)) / 2,
    "\u221a2": math.sqrt(2),
    "ln 2": math.log(2),
    "ln 10": math.log(10),
    "1/\u03c0": 1 / math.pi,
    "\u03b3": 0.5772156649015329,
}
# Names that can also be typed straight into an operand field.
CONSTANT_ALIASES = {
    "pi": math.pi,
    "\u03c0": math.pi,
    "e": math.e,
    "euler": math.e,
    "tau": math.tau,
    "\u03c4": math.tau,
    "phi": CONSTANTS["\u03c6"],
    "\u03c6": CONSTANTS["\u03c6"],
    "sqrt2": math.sqrt(2),
    "\u221a2": math.sqrt(2),
    "ln2": math.log(2),
    "ln10": math.log(10),
    "gamma": CONSTANTS["\u03b3"],
    "\u03b3": CONSTANTS["\u03b3"],
}

# ---------------------------------------------------------------- theme ----
BG = "#0e1120"
CARD = "#171b2e"
CARD_HI = "#20253d"
FIELD = "#0b0e1a"
DISPLAY = "#090c17"
BORDER = "#2a3050"
TEXT = "#e8ebf7"
MUTED = "#8a92b2"
ACCENT = "#6c8cff"
ACCENT_HI = "#8aa3ff"
OK = "#4ade80"
WARN = "#fbbf24"
BAD = "#f87171"
IDLE = "#6b7394"


def float_to_bits(value):
    """Return the raw IEEE-754 binary64 representation of a Python float."""
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def bits_to_float(value):
    """Convert raw IEEE-754 binary64 bits to a Python float."""
    return struct.unpack(">d", struct.pack(">Q", value))[0]


def format_number(value):
    """Display a float with the shortest decimal that round-trips to binary64."""
    return repr(value)


def make_command(left, right, operation):
    """Build the 17-byte command consumed by calculator_bridge.cpp."""
    try:
        opcode = OPERATIONS[operation][0]
    except KeyError as error:
        raise ValueError(f"unsupported operation: {operation}") from error
    return struct.pack(
        COMMAND_FORMAT, opcode, float_to_bits(left), float_to_bits(right)
    )


def parse_response(response):
    """Decode the 9-byte UART response into a float and status byte."""
    if len(response) != RESPONSE_SIZE:
        raise ValueError(
            f"incomplete response: received {len(response)} of {RESPONSE_SIZE} bytes"
        )
    result_bits, status = struct.unpack(RESPONSE_FORMAT, response)
    return bits_to_float(result_bits), result_bits, status


def read_exact(serial_port, size):
    data = serial_port.read(size)
    if len(data) != size:
        raise TimeoutError(f"received {len(data)} of {size} response bytes")
    return data


def pick_font(root, candidates, fallback="TkDefaultFont"):
    available = set(tkfont.families(root))
    for name in candidates:
        if name in available:
            return name
    return fallback


class CalculatorApp:
    def __init__(self, root, port, baud):
        self.root = root
        self.serial_port = None
        self.port = port
        self.baud = baud
        self.busy = False

        root.title("FloatMega328P Calculator")
        root.resizable(False, False)
        root.configure(bg=BG)
        root.protocol("WM_DELETE_WINDOW", self.close)

        self.ui_font = pick_font(
            root, ("Segoe UI Variable", "Segoe UI", "SF Pro Text", "Helvetica Neue", "Inter", "DejaVu Sans")
        )
        self.mono_font = pick_font(
            root, ("Cascadia Mono", "Consolas", "SF Mono", "Menlo", "DejaVu Sans Mono"), "TkFixedFont"
        )

        self.left = tk.StringVar(value="2")
        self.right = tk.StringVar(value="3")
        self.operation = tk.StringVar(value="+")
        self.operand_target = tk.StringVar(value="A")
        self.result = tk.StringVar(value="Press = to calculate")
        self.status = tk.StringVar(value=f"Disconnected - {self.port}")
        self.details = tk.StringVar(value="")

        self._build_styles()
        self._build_layout()

        root.bind("<Return>", lambda _event: self.calculate())
        self._refresh_operation_buttons()
        self._set_status_dot(IDLE)

    # ------------------------------------------------------------ styling --
    def _build_styles(self):
        style = ttk.Style(self.root)
        style.theme_use("clam")
        f = self.ui_font

        style.configure(
            "Field.TEntry",
            fieldbackground=FIELD,
            foreground=TEXT,
            insertcolor=ACCENT_HI,
            bordercolor=BORDER,
            lightcolor=BORDER,
            darkcolor=BORDER,
            padding=(12, 16),
            font=(self.mono_font, 28),
        )
        style.map(
            "Field.TEntry",
            bordercolor=[("focus", ACCENT)],
            lightcolor=[("focus", ACCENT)],
            darkcolor=[("focus", ACCENT)],
            fieldbackground=[("focus", FIELD)],
        )

        base = dict(borderwidth=0, focusthickness=0, focuscolor=CARD, relief="flat")

        style.configure(
            "Op.TButton", background=CARD_HI, foreground=TEXT,
            font=(self.mono_font, 15, "bold"), padding=(0, 8), width=3, **base
        )
        style.map("Op.TButton", background=[("active", BORDER)])
        style.configure(
            "OpSel.TButton", background=ACCENT, foreground="#0b0e1a",
            font=(self.mono_font, 15, "bold"), padding=(0, 8), width=3, **base
        )
        style.map("OpSel.TButton", background=[("active", ACCENT_HI)])

        style.configure(
            "Equals.TButton", background=ACCENT, foreground="#0b0e1a",
            font=(self.mono_font, 18, "bold"), padding=(18, 6), **base
        )
        style.map(
            "Equals.TButton",
            background=[("disabled", BORDER), ("active", ACCENT_HI)],
            foreground=[("disabled", MUTED)],
        )

        style.configure(
            "Chip.TButton", background=CARD_HI, foreground=TEXT,
            font=(f, 10), padding=(8, 6), **base
        )
        style.map("Chip.TButton", background=[("active", BORDER)])

        style.configure(
            "Seg.Toolbutton", background=CARD_HI, foreground=MUTED,
            font=(f, 10, "bold"), padding=(14, 3), borderwidth=0,
            focuscolor=CARD, relief="flat",
        )
        style.map(
            "Seg.Toolbutton",
            background=[("selected", ACCENT), ("active", BORDER)],
            foreground=[("selected", "#0b0e1a")],
        )

        style.configure(
            "Ghost.TButton", background=CARD, foreground=ACCENT_HI,
            font=(f, 10, "bold"), padding=(14, 6), bordercolor=BORDER,
            lightcolor=BORDER, darkcolor=BORDER, borderwidth=1,
            focuscolor=CARD, relief="flat",
        )
        style.map("Ghost.TButton", background=[("active", CARD_HI)])

    def _card(self, parent, **grid):
        outer = tk.Frame(parent, bg=BORDER)
        inner = tk.Frame(outer, bg=CARD, padx=16, pady=14)
        inner.pack(fill="both", expand=True, padx=1, pady=1)
        outer.grid(**grid)
        return inner

    def _label(self, parent, text="", **kw):
        kw.setdefault("bg", parent.cget("bg"))
        kw.setdefault("fg", MUTED)
        kw.setdefault("font", (self.ui_font, 10))
        return tk.Label(parent, text=text, **kw)

    # ------------------------------------------------------------- layout --
    def _build_layout(self):
        frame = tk.Frame(self.root, bg=BG, padx=22, pady=20)
        frame.grid()

        # Header
        header = tk.Frame(frame, bg=BG)
        header.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 14))
        self._label(
            header, "FloatMega328P", fg=TEXT, font=(self.ui_font, 20, "bold")
        ).pack(anchor="w")
        self._label(
            header, "The FPGA does the arithmetic when you press =",
            font=(self.ui_font, 10),
        ).pack(anchor="w")

        # Inputs card
        card = self._card(frame, row=1, column=0, sticky="ew", pady=(0, 12))
        for col, name in ((0, "OPERAND A"), (1, "OPERATION"), (2, "OPERAND B")):
            self._label(card, name, font=(self.ui_font, 8, "bold")).grid(
                row=0, column=col, sticky="w", padx=4, pady=(0, 4)
            )

        ttk.Entry(
            card, textvariable=self.left, width=9, justify="right", style="Field.TEntry"
        ).grid(row=1, column=0, padx=4, sticky="ns")

        ops = tk.Frame(card, bg=CARD)
        ops.grid(row=1, column=1, padx=8)
        self.op_buttons = {}
        for index, symbol in enumerate(OPERATIONS):
            button = ttk.Button(
                ops, text=symbol, style="Op.TButton",
                command=lambda s=symbol: self.set_operation(s),
            )
            button.grid(row=index // 2, column=index % 2, padx=2, pady=2)
            self.op_buttons[symbol] = button

        ttk.Entry(
            card, textvariable=self.right, width=9, justify="right", style="Field.TEntry"
        ).grid(row=1, column=2, padx=4, sticky="ns")

        self.equals_button = ttk.Button(
            card, text="=", style="Equals.TButton", command=self.calculate
        )
        self.equals_button.grid(row=1, column=3, padx=(12, 0), sticky="ns")

        # Presets card
        presets = self._card(
            frame, row=1, column=1, rowspan=4, sticky="nsew", padx=(14, 0), pady=(0, 12)
        )
        top = tk.Frame(presets, bg=CARD)
        top.grid(row=0, column=0, columnspan=3, sticky="ew", pady=(0, 8))
        self._label(
            top, "PRESET VALUES", font=(self.ui_font, 8, "bold")
        ).pack(side="left")
        seg = tk.Frame(top, bg=CARD)
        seg.pack(side="right")
        self._label(seg, "Put into", font=(self.ui_font, 9)).pack(side="left", padx=(0, 6))
        for value in ("A", "B"):
            ttk.Radiobutton(
                seg, text=value, variable=self.operand_target, value=value,
                style="Seg.Toolbutton",
            ).pack(side="left", padx=1)

        self._label(
            presets, "Special & unsupported IEEE-754 values", font=(self.ui_font, 9)
        ).grid(row=1, column=0, columnspan=3, sticky="w", padx=3, pady=(0, 2))
        for index, (label, value) in enumerate(SPECIAL_VALUES.items()):
            ttk.Button(
                presets, text=label, style="Chip.TButton", width=10,
                command=lambda selected=value: self.set_preset(selected),
            ).grid(row=2 + index // 3, column=index % 3, padx=3, pady=3, sticky="ew")
        self._label(
            presets,
            "Inf, NaN, and subnormal values are sent to the FPGA to show its status.",
            font=(self.ui_font, 9), wraplength=300, justify="left",
        ).grid(row=4, column=0, columnspan=3, pady=(4, 0), sticky="w", padx=3)

        self._label(
            presets, "Constants (rounded to the nearest 64-bit double)",
            font=(self.ui_font, 9), wraplength=300, justify="left",
        ).grid(row=5, column=0, columnspan=3, sticky="w", padx=3, pady=(12, 2))
        for index, (label, value) in enumerate(CONSTANTS.items()):
            ttk.Button(
                presets, text=label, style="Chip.TButton", width=10,
                command=lambda selected=repr(value): self.set_preset(selected),
            ).grid(row=6 + index // 3, column=index % 3, padx=3, pady=3, sticky="ew")
        for col in range(3):
            presets.columnconfigure(col, weight=1)

        # Display
        display_outer = tk.Frame(frame, bg=BORDER)
        display_outer.grid(row=2, column=0, sticky="ew", pady=(0, 12))
        display = tk.Frame(display_outer, bg=DISPLAY, padx=18, pady=16)
        display.pack(fill="both", expand=True, padx=1, pady=1)
        self.result_label = tk.Label(
            display, textvariable=self.result, bg=DISPLAY, fg=TEXT,
            font=(self.mono_font, 22, "bold"), anchor="e",
        )
        self.result_label.pack(fill="x")
        tk.Label(
            display, textvariable=self.details, bg=DISPLAY, fg=MUTED,
            font=(self.mono_font, 9), anchor="e", justify="right", wraplength=440,
        ).pack(fill="x", pady=(6, 0))

        # Status banner
        banner_outer = tk.Frame(frame, bg=BORDER)
        banner_outer.grid(row=3, column=0, sticky="ew", pady=(0, 12))
        banner = tk.Frame(banner_outer, bg=CARD, padx=14, pady=12)
        banner.pack(fill="both", expand=True, padx=1, pady=1)
        self.status_dot = tk.Label(
            banner, text="\u25CF", bg=CARD, fg=IDLE, font=(self.ui_font, 16)
        )
        self.status_dot.pack(side="left", anchor="n")
        self.status_label = tk.Label(
            banner, textvariable=self.status, bg=CARD, fg=TEXT,
            font=(self.ui_font, 12, "bold"), wraplength=460,
            justify="left", anchor="w",
        )
        self.status_label.pack(side="left", padx=(8, 0), fill="x", expand=True)

        # Footer
        footer = tk.Frame(frame, bg=BG)
        footer.grid(row=4, column=0, sticky="ew")
        self.connect_button = ttk.Button(
            footer, text="Connect", style="Ghost.TButton", command=self.connect
        )
        self.connect_button.pack(side="right")

    def _set_status_dot(self, color):
        self.status_dot.configure(fg=color)
        self.status_label.configure(fg=TEXT if color in (IDLE, OK) else color)

    def _refresh_operation_buttons(self):
        selected = self.operation.get()
        for symbol, button in self.op_buttons.items():
            button.configure(style="OpSel.TButton" if symbol == selected else "Op.TButton")

    def set_operation(self, symbol):
        self.operation.set(symbol)
        self._refresh_operation_buttons()

    # ----------------------------------------------------------- behavior --
    def connect(self):
        try:
            import serial

            self.serial_port = serial.Serial(self.port, self.baud, timeout=2.0)
            self.serial_port.reset_input_buffer()
        except (ImportError, OSError) as error:
            self.serial_port = None
            self._set_status_dot(BAD)
            messagebox.showerror(
                "Connection failed",
                f"Could not open {self.port} at {self.baud} baud.\n\n{error}",
            )
            return
        self.status.set(f"Connected to {self.port} at {self.baud} baud")
        self._set_status_dot(OK)
        self.connect_button.configure(text="Reconnect")

    def set_preset(self, value):
        target = self.left if self.operand_target.get() == "A" else self.right
        target.set(value)

    @staticmethod
    def parse_number(text):
        cleaned = text.strip()
        negative = cleaned.startswith("-")
        name = cleaned.lstrip("+-").lower()
        if name in CONSTANT_ALIASES:
            value = CONSTANT_ALIASES[name]
            return -value if negative else value
        try:
            return float(cleaned)
        except ValueError as error:
            raise ValueError(
                "Enter a decimal number, a constant name (pi, e, tau, phi), "
                "or use one of the preset buttons."
            ) from error

    def calculate(self):
        if self.busy:
            return
        try:
            left = self.parse_number(self.left.get())
            right = self.parse_number(self.right.get())
        except ValueError as error:
            messagebox.showerror("Invalid number", str(error))
            return
        if self.serial_port is None or not self.serial_port.is_open:
            self.connect()
        if self.serial_port is None or not self.serial_port.is_open:
            return

        operation = self.operation.get()
        try:
            command = make_command(left, right, operation)
        except (KeyError, ValueError) as error:
            messagebox.showerror("Invalid operation", str(error))
            return

        self.busy = True
        self.equals_button.configure(state="disabled")
        self.status.set("Sending IEEE-754 values through the ATmega328P...")
        self._set_status_dot(WARN)
        threading.Thread(
            target=self._exchange, args=(command, left, right, operation), daemon=True
        ).start()

    def _exchange(self, command, left, right, operation):
        try:
            self.serial_port.write(command)
            self.serial_port.flush()
            response = read_exact(self.serial_port, RESPONSE_SIZE)
            result, result_bits, status = parse_response(response)
            error = None
        except (OSError, TimeoutError, ValueError) as caught:
            result = result_bits = status = None
            error = caught
        self.root.after(
            0, self._show_result, left, right, operation, result, result_bits, status, error
        )

    def _show_result(
        self, left, right, operation, result, result_bits, status, error
    ):
        self.busy = False
        self.equals_button.configure(state="normal")
        if error is not None:
            self.status.set("Communication error")
            self._set_status_dot(BAD)
            self.result_label.configure(fg=BAD)
            messagebox.showerror("Calculator error", str(error))
            return
        if status:
            self.result.set("No valid result")
            self.status.set(STATUS_MESSAGES.get(status, f"FPGA status 0x{status:02X}"))
            self._set_status_dot(WARN)
            self.result_label.configure(fg=WARN)
        else:
            self.result.set(format_number(result))
            self.status.set("Calculated by the FPGA")
            self._set_status_dot(OK)
            self.result_label.configure(fg=TEXT)
        self.details.set(
            f"{format_number(left)} {operation} {format_number(right)} = "
            f"{self._format_operand(result)}\n"
            f"status: 0x{status:02X}   |   result bits: 0x{result_bits:016X}"
        )

    @staticmethod
    def _format_operand(value):
        return format_number(value)

    def close(self):
        if self.serial_port is not None and self.serial_port.is_open:
            self.serial_port.close()
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description="FloatMega328P calculator GUI")
    parser.add_argument("--port", default="COM9", help="UART port (default: COM9)")
    parser.add_argument(
        "--baud", type=int, default=DEFAULT_BAUD, help="UART baud rate (default: 115200)"
    )
    args = parser.parse_args()

    root = tk.Tk()
    CalculatorApp(root, args.port, args.baud)
    root.mainloop()


if __name__ == "__main__":
    main()