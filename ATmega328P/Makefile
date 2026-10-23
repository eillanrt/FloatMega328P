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
MAIN_ELF = main.elf
MAIN_HEX = main.hex
SCOREBOARD_ELF = scoreboard.elf
SCOREBOARD_HEX = scoreboard.hex
RAND_SCOREBOARD_ELF = rand_scoreboard.elf
RAND_SCOREBOARD_HEX = rand_scoreboard.hex
BENCHMARK_ELF = benchmark.elf
BENCHMARK_HEX = benchmark.hex

.PHONY: all compile-main compile-scoreboard compile-rand-scoreboard \
	compile-benchmark run-main run-scoreboard run-rand-scoreboard \
	run-benchmark monitor clean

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

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

benchmark.o: CXXFLAGS += -mdouble=64

benchmark_FloatMega328P_Host.o: lib/FloatMega328P_Host.cpp
	$(CXX) $(CXXFLAGS) -mdouble=64 -DENABLE_PROFILING=1 -c $< -o $@

$(MAIN_ELF): main.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(SCOREBOARD_ELF): scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(RAND_SCOREBOARD_ELF): rand_scoreboard.o $(LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(BENCHMARK_ELF): benchmark.o $(BENCHMARK_LIB_OBJS)
	$(CXX) -mmcu=$(MCU) $^ -o $@

$(MAIN_HEX): $(MAIN_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(SCOREBOARD_HEX): $(SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(RAND_SCOREBOARD_HEX): $(RAND_SCOREBOARD_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(BENCHMARK_HEX): $(BENCHMARK_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

# Read serial output using Python's built-in serial monitor
monitor:
	python -m serial.tools.miniterm $(PORT) $(MONITOR_BAUD)

clean:
	rm -f main.o scoreboard.o rand_scoreboard.o benchmark.o $(LIB_OBJS) \
		benchmark_FloatMega328P_Host.o \
		$(MAIN_ELF) $(MAIN_HEX) \
		$(SCOREBOARD_ELF) $(SCOREBOARD_HEX) \
		$(RAND_SCOREBOARD_ELF) $(RAND_SCOREBOARD_HEX) \
		$(BENCHMARK_ELF) $(BENCHMARK_HEX)