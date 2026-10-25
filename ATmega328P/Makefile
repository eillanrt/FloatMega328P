MCU = atmega328p
F_CPU = 16000000UL

# Arduino Uno bootloader settings
PROGRAMMER = arduino
BAUD = 115200
# Update PORT to match your system (e.g., COM3 on Windows, /dev/ttyUSB0 or /dev/ttyACM0 on Linux)
PORT = COM9

# Serial Monitor Baud Rate (set to whatever UART baud you configured in your code, e.g., 9600 or 115200)
MONITOR_BAUD = 115200

CXX = avr-g++
OBJCOPY = avr-objcopy
SIZE = avr-size
AVRDUDE = avrdude

# Include directories
INCLUDES = -I. -Ilib -Ilib/SPI -Ilib/UART -Ilib/Timer
PYTHON = python
BENCHMARK_SCRIPT = ../verification/benchmark.py
KALMAN_SCRIPT = ../verification/kalman.py
STRESS_TEST_SCRIPT = ../verification/stress_test.py

CXXFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra $(INCLUDES)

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
MAIN_ELF = main.elf
MAIN_HEX = main.hex
SCOREBOARD_ELF = scoreboard.elf
SCOREBOARD_HEX = scoreboard.hex
RAND_SCOREBOARD_ELF = rand_scoreboard.elf
RAND_SCOREBOARD_HEX = rand_scoreboard.hex
BENCHMARK_ELF = benchmark.elf
BENCHMARK_HEX = benchmark.hex
STRESS_TEST_ELF = stress_test.elf
STRESS_TEST_HEX = stress_test.hex
KALMAN_ELF = kalman.elf
KALMAN_HEX = kalman.hex

.PHONY: all compile-main compile-scoreboard compile-rand-scoreboard \
	compile-benchmark compile-kalman compile-stress-test run-main run-scoreboard \
	run-rand-scoreboard run-benchmark run-kalman run-stress-test monitor clean

# Build the simple library-usage example by default.
all: compile-main

compile-main: $(MAIN_HEX)
	$(SIZE) $(MAIN_ELF)

compile-scoreboard: $(SCOREBOARD_HEX)
	$(SIZE) $(SCOREBOARD_ELF)

compile-rand-scoreboard: $(RAND_SCOREBOARD_HEX)
	$(SIZE) $(RAND_SCOREBOARD_ELF)

compile-benchmark: $(BENCHMARK_HEX)
	$(SIZE) $(BENCHMARK_ELF)

compile-stress-test: $(STRESS_TEST_HEX)
	$(SIZE) $(STRESS_TEST_ELF)

compile-kalman: $(KALMAN_HEX)
	$(SIZE) $(KALMAN_ELF)

# On an embedded board, "run" means flash the selected application.
run-main: $(MAIN_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(MAIN_HEX):i

run-scoreboard: $(SCOREBOARD_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(SCOREBOARD_HEX):i

run-rand-scoreboard: $(RAND_SCOREBOARD_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(RAND_SCOREBOARD_HEX):i

run-benchmark: $(BENCHMARK_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(BENCHMARK_HEX):i
	$(PYTHON) $(BENCHMARK_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

run-stress-test: $(STRESS_TEST_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(STRESS_TEST_HEX):i
	$(PYTHON) $(STRESS_TEST_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

run-kalman: $(KALMAN_HEX)
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(KALMAN_HEX):i
	$(PYTHON) $(KALMAN_SCRIPT) --port $(PORT) --baud $(MONITOR_BAUD)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

benchmark.o: CXXFLAGS += -mdouble=64
stress_test.o: CXXFLAGS += -mdouble=64
kalman.o: CXXFLAGS += -mdouble=64

benchmark_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -mdouble=64 -DENABLE_PROFILING=0 -c $< -o $@

kalman_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -mdouble=64 -DENABLE_PROFILING=0 -c $< -o $@

$(MAIN_ELF): main.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(SCOREBOARD_ELF): scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(RAND_SCOREBOARD_ELF): rand_scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(BENCHMARK_ELF): benchmark.o $(BENCHMARK_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(STRESS_TEST_ELF): stress_test.o $(BENCHMARK_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(KALMAN_ELF): kalman.o $(KALMAN_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(MAIN_HEX): $(MAIN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(SCOREBOARD_HEX): $(SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(RAND_SCOREBOARD_HEX): $(RAND_SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(BENCHMARK_HEX): $(BENCHMARK_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(STRESS_TEST_HEX): $(STRESS_TEST_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(KALMAN_HEX): $(KALMAN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

# Read serial output using Python's built-in serial monitor
monitor:
	python -m serial.tools.miniterm $(PORT) $(MONITOR_BAUD)

clean:
	rm -f main.o scoreboard.o rand_scoreboard.o benchmark.o $(LIB_OBJS) \
		benchmark_FloatMega328P_Host.o \
		kalman_FloatMega328P_Host.o \
		$(MAIN_ELF) $(MAIN_HEX) \
		$(SCOREBOARD_ELF) $(SCOREBOARD_HEX) \
		$(RAND_SCOREBOARD_ELF) $(RAND_SCOREBOARD_HEX) \
		$(BENCHMARK_ELF) $(BENCHMARK_HEX) \
		stress_test.o $(STRESS_TEST_ELF) $(STRESS_TEST_HEX) \
		kalman.o $(KALMAN_ELF) $(KALMAN_HEX)