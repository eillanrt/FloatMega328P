MCU = atmega328p
F_CPU = 16000000UL

# Arduino Uno bootloader settings
PROGRAMMER = arduino
# PROGRAMMER = usbasp
BAUD ?= 115200
# Update PORT to match your system (e.g., COM3 on Windows, /dev/ttyUSB0 or /dev/ttyACM0 on Linux)
PORT ?= COM9

# Serial Monitor Baud Rate (set to whatever UART baud you configured in your code, e.g., 9600 or 115200)
MONITOR_BAUD ?= 115200

CXX = avr-g++
OBJCOPY = avr-objcopy
SIZE = avr-size
AVRDUDE = avrdude
FLASH = $(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D

# Include directories
INCLUDES = -I. -Ilib -Ilib/SPI -Ilib/UART -Ilib/Timer
PYTHON = python
BENCHMARK_SCRIPT = ../verification/benchmark.py
KALMAN_SCRIPT = ../verification/kalman.py
STRESS_TEST_SCRIPT = ../verification/stress_test.py
NEWTON_RAPHSON_SCRIPT = ../verification/newton_raphson.py
NEWTON_RAPHSON_BENCHMARK_SCRIPT = ../verification/newton_raphson_benchmark.py
GAUSS_JORDAN_SCRIPT = ../verification/gauss_jordan.py
GAUSS_JORDAN_BENCHMARK_SCRIPT = ../verification/gauss_jordan_benchmark.py

CXXFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -mdouble=64 $(INCLUDES)
STRESS_BATCH_FLAGS = -DFLOATMEGA328P_SPI_KHZ=8000 -DTOTAL_OPS=100000UL -DRUNS=3

# The applications use the same library sources but have different
# entry points and output files.
LIB_SRCS = lib/FloatMega328P_Host.cpp \
           lib/SPI/SPI.cpp \
           lib/UART/UART.cpp \
           lib/Timer/Timer.cpp

LIB_OBJS = $(LIB_SRCS:.cpp=.o)
BENCHMARK_LIB_OBJS = benchmark_FloatMega328P_Host.o \
                     $(filter-out lib/FloatMega328P_Host.o,$(LIB_OBJS))
KALMAN_LIB_OBJS = kalman_FloatMega328P_Host.o \
                  $(filter-out lib/FloatMega328P_Host.o,$(LIB_OBJS))
STRESS_BATCH_LIB_OBJS = stress_batch_FloatMega328P_Host.o \
                        $(filter-out lib/FloatMega328P_Host.o,$(LIB_OBJS))
MAIN_ELF = main.elf
MAIN_HEX = main.hex
SCOREBOARD_ELF = scoreboard.elf
SCOREBOARD_HEX = scoreboard.hex
RAND_SCOREBOARD_ELF = rand_scoreboard.elf
RAND_SCOREBOARD_HEX = rand_scoreboard.hex
CALCULATOR_BRIDGE_ELF = calculator_bridge.elf
CALCULATOR_BRIDGE_HEX = calculator_bridge.hex
BENCHMARK_ELF = benchmark.elf
BENCHMARK_HEX = benchmark.hex
STRESS_TEST_ELF = stress_test.elf
STRESS_TEST_HEX = stress_test.hex
KALMAN_ELF = kalman.elf
KALMAN_HEX = kalman.hex
NEWTON_RAPHSON_ELF = newton_raphson.elf
NEWTON_RAPHSON_HEX = newton_raphson.hex
NEWTON_RAPHSON_BENCHMARK_ELF = newton_raphson_benchmark.elf
NEWTON_RAPHSON_BENCHMARK_HEX = newton_raphson_benchmark.hex
GAUSS_JORDAN_ELF = gauss_jordan.elf
GAUSS_JORDAN_HEX = gauss_jordan.hex
GAUSS_JORDAN_BENCHMARK_ELF = gauss_jordan_benchmark.elf
GAUSS_JORDAN_BENCHMARK_HEX = gauss_jordan_benchmark.hex
LATENCY_ELF = latency.elf
LATENCY_HEX = latency.hex
OBJ_3_4_ELF = obj.3.4.elf
OBJ_3_4_HEX = obj.3.4.hex
OBJ_3_8_ELF = obj.3.8.elf
OBJ_3_8_HEX = obj.3.8.hex
STRESS_BATCH_ELF = stress_batch_3_4_3_6.elf
STRESS_BATCH_HEX = stress_batch_3_4_3_6.hex

.PHONY: all build-main build-scoreboard build-rand-scoreboard build-calculator-bridge \
    build-benchmark build-kalman build-stress-test build-batch-crossover build-newton-raphson \
    build-newton-raphson-benchmark build-gauss-jordan \
    build-gauss-jordan-benchmark build-latency build-obj-3-4 build-obj-3-8 build-stress-batch \
    flash-main flash-scoreboard flash-rand-scoreboard flash-calculator-bridge flash-benchmark \
    flash-kalman flash-stress-test flash-batch-crossover flash-newton-raphson \
    flash-newton-raphson-benchmark flash-gauss-jordan \
    flash-gauss-jordan-benchmark flash-latency flash-obj-3-4 flash-obj-3-8 \
    flash-stress-batch monitor clean FORCE

# Build the simple library-usage example by default.
all: build-main

FORCE:

build-main: $(MAIN_HEX)
	$(SIZE) $(MAIN_ELF)

build-scoreboard: $(SCOREBOARD_HEX)
	$(SIZE) $(SCOREBOARD_ELF)

build-rand-scoreboard: $(RAND_SCOREBOARD_HEX)
	$(SIZE) $(RAND_SCOREBOARD_ELF)

build-calculator-bridge: $(CALCULATOR_BRIDGE_HEX)
	$(SIZE) $(CALCULATOR_BRIDGE_ELF)

build-benchmark: $(BENCHMARK_HEX)
	$(SIZE) $(BENCHMARK_ELF)

build-stress-test: $(STRESS_TEST_HEX)
	$(SIZE) $(STRESS_TEST_ELF)

build-kalman: $(KALMAN_HEX)
	$(SIZE) $(KALMAN_ELF)

build-newton-raphson: $(NEWTON_RAPHSON_HEX)
	$(SIZE) $(NEWTON_RAPHSON_ELF)

build-newton-raphson-benchmark: $(NEWTON_RAPHSON_BENCHMARK_HEX)
	$(SIZE) $(NEWTON_RAPHSON_BENCHMARK_ELF)

build-gauss-jordan: $(GAUSS_JORDAN_HEX)
	$(SIZE) $(GAUSS_JORDAN_ELF)

build-gauss-jordan-benchmark: $(GAUSS_JORDAN_BENCHMARK_HEX)
	$(SIZE) $(GAUSS_JORDAN_BENCHMARK_ELF)

build-latency: $(LATENCY_HEX)
	$(SIZE) $(LATENCY_ELF)

build-obj-3-4: $(OBJ_3_4_HEX)
	$(SIZE) $(OBJ_3_4_ELF)

build-obj-3-8: $(OBJ_3_8_HEX)
	$(SIZE) $(OBJ_3_8_ELF)

build-stress-batch: $(STRESS_BATCH_HEX)
	$(SIZE) $(STRESS_BATCH_ELF)

# Flash the selected application; verifier targets also run their host checker.
flash-main: $(MAIN_HEX)
	$(FLASH) -U flash:w:$(MAIN_HEX):i

flash-scoreboard: $(SCOREBOARD_HEX)
	$(FLASH) -U flash:w:$(SCOREBOARD_HEX):i

flash-rand-scoreboard: $(RAND_SCOREBOARD_HEX)
	$(FLASH) -U flash:w:$(RAND_SCOREBOARD_HEX):i

flash-calculator-bridge: $(CALCULATOR_BRIDGE_HEX)
	$(FLASH) -U flash:w:$(CALCULATOR_BRIDGE_HEX):i

flash-latency: $(LATENCY_HEX)
	$(FLASH) -U flash:w:$(LATENCY_HEX):i

flash-obj-3-4: $(OBJ_3_4_HEX)
	$(FLASH) -U flash:w:$(OBJ_3_4_HEX):i

flash-obj-3-8: $(OBJ_3_8_HEX)
	$(FLASH) -U flash:w:$(OBJ_3_8_HEX):i

flash-stress-batch: $(STRESS_BATCH_HEX)
	$(FLASH) -U flash:w:$(STRESS_BATCH_HEX):i

flash-benchmark: FORCE
	$(MAKE) clean
	$(MAKE) $(BENCHMARK_HEX)
	$(FLASH) -U flash:w:$(BENCHMARK_HEX):i
	$(PYTHON) $(BENCHMARK_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD) --timeout 120

flash-stress-test: $(STRESS_TEST_HEX)
	$(FLASH) -U flash:w:$(STRESS_TEST_HEX):i
	$(PYTHON) $(STRESS_TEST_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

flash-kalman: $(KALMAN_HEX)
	$(FLASH) -U flash:w:$(KALMAN_HEX):i
	$(PYTHON) $(KALMAN_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

flash-newton-raphson: $(NEWTON_RAPHSON_HEX)
	$(FLASH) -U flash:w:$(NEWTON_RAPHSON_HEX):i
	$(PYTHON) $(NEWTON_RAPHSON_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

flash-newton-raphson-benchmark: $(NEWTON_RAPHSON_BENCHMARK_HEX)
	$(FLASH) -U flash:w:$(NEWTON_RAPHSON_BENCHMARK_HEX):i
	$(PYTHON) $(NEWTON_RAPHSON_BENCHMARK_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

flash-gauss-jordan: $(GAUSS_JORDAN_HEX)
	$(FLASH) -U flash:w:$(GAUSS_JORDAN_HEX):i
	$(PYTHON) $(GAUSS_JORDAN_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

flash-gauss-jordan-benchmark: $(GAUSS_JORDAN_BENCHMARK_HEX)
	$(FLASH) -U flash:w:$(GAUSS_JORDAN_BENCHMARK_HEX):i
	$(PYTHON) $(GAUSS_JORDAN_BENCHMARK_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

benchmark_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -DENABLE_PROFILING=0 -c $< -o $@

benchmark.o: FORCE

$(BENCHMARK_ELF): FORCE

$(BENCHMARK_HEX): FORCE

kalman_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -DENABLE_PROFILING=0 -c $< -o $@

$(MAIN_ELF): main.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(SCOREBOARD_ELF): scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(RAND_SCOREBOARD_ELF): rand_scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(CALCULATOR_BRIDGE_ELF): calculator_bridge.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(BENCHMARK_ELF): benchmark.o $(BENCHMARK_LIB_OBJS) FORCE
	$(CXX) -mmcu=$(MCU) $(filter-out FORCE,$^) -o $@

$(STRESS_TEST_ELF): stress_test.o $(BENCHMARK_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(KALMAN_ELF): kalman.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(NEWTON_RAPHSON_ELF): newton_raphson.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(NEWTON_RAPHSON_BENCHMARK_ELF): newton_raphson_benchmark.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(GAUSS_JORDAN_ELF): gauss_jordan.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(GAUSS_JORDAN_BENCHMARK_ELF): gauss_jordan_benchmark.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(LATENCY_ELF): latency.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(OBJ_3_4_ELF): obj.3.4.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(OBJ_3_8_ELF): obj.3.8.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

stress_batch_3_4_3_6.o: stress_batch\ 3.4-3.6.cpp
	$(CXX) $(CXXFLAGS) $(STRESS_BATCH_FLAGS) -c "$<" -o "$@"

stress_batch_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -DFLOATMEGA328P_SPI_KHZ=8000 -c $< -o $@

$(STRESS_BATCH_ELF): stress_batch_3_4_3_6.o $(STRESS_BATCH_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(MAIN_HEX): $(MAIN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(SCOREBOARD_HEX): $(SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(RAND_SCOREBOARD_HEX): $(RAND_SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(CALCULATOR_BRIDGE_HEX): $(CALCULATOR_BRIDGE_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(BENCHMARK_HEX): $(BENCHMARK_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(STRESS_TEST_HEX): $(STRESS_TEST_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(KALMAN_HEX): $(KALMAN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(NEWTON_RAPHSON_HEX): $(NEWTON_RAPHSON_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(NEWTON_RAPHSON_BENCHMARK_HEX): $(NEWTON_RAPHSON_BENCHMARK_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(GAUSS_JORDAN_HEX): $(GAUSS_JORDAN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(GAUSS_JORDAN_BENCHMARK_HEX): $(GAUSS_JORDAN_BENCHMARK_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(LATENCY_HEX): $(LATENCY_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(OBJ_3_4_HEX): $(OBJ_3_4_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(OBJ_3_8_HEX): $(OBJ_3_8_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(STRESS_BATCH_HEX): $(STRESS_BATCH_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

# Read serial output using Python's built-in serial monitor
monitor:
	python -m serial.tools.miniterm $(PORT) $(MONITOR_BAUD)

clean:
	rm -f main.o scoreboard.o rand_scoreboard.o benchmark.o $(LIB_OBJS) \
	    benchmark_FloatMega328P_Host.o \
	    kalman_FloatMega328P_Host.o \
	    stress_batch_FloatMega328P_Host.o \
	    $(MAIN_ELF) $(MAIN_HEX) \
	    $(SCOREBOARD_ELF) $(SCOREBOARD_HEX) \
	    $(RAND_SCOREBOARD_ELF) $(RAND_SCOREBOARD_HEX) \
	    calculator_bridge.o $(CALCULATOR_BRIDGE_ELF) $(CALCULATOR_BRIDGE_HEX) \
	    $(BENCHMARK_ELF) $(BENCHMARK_HEX) \
	    stress_test.o $(STRESS_TEST_ELF) $(STRESS_TEST_HEX) \
	    kalman.o $(KALMAN_ELF) $(KALMAN_HEX) \
	    newton_raphson.o $(NEWTON_RAPHSON_ELF) $(NEWTON_RAPHSON_HEX) \
	    newton_raphson_benchmark.o $(NEWTON_RAPHSON_BENCHMARK_ELF) \
	    $(NEWTON_RAPHSON_BENCHMARK_HEX) \
	    gauss_jordan.o $(GAUSS_JORDAN_ELF) $(GAUSS_JORDAN_HEX) \
	    gauss_jordan_benchmark.o $(GAUSS_JORDAN_BENCHMARK_ELF) \
	    $(GAUSS_JORDAN_BENCHMARK_HEX) \
	    latency.o $(LATENCY_ELF) $(LATENCY_HEX) \
	    obj.3.4.o $(OBJ_3_4_ELF) $(OBJ_3_4_HEX) \
	    obj.3.8.o $(OBJ_3_8_ELF) $(OBJ_3_8_HEX) \
	    stress_batch_3_4_3_6.o $(STRESS_BATCH_ELF) $(STRESS_BATCH_HEX)
