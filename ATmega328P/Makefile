MCU = atmega328p
F_CPU = 16000000UL

# Arduino Uno bootloader settings
PROGRAMMER = arduino
BAUD = 115200
# Update PORT to match your system (e.g., COM3 on Windows, /dev/ttyUSB0 or /dev/ttyACM0 on Linux)
PORT = COM8

# Serial Monitor Baud Rate (set to whatever UART baud you configured in your code, e.g., 9600 or 115200)
MONITOR_BAUD = 115200

CXX = avr-g++
OBJCOPY = avr-objcopy
SIZE = avr-size
AVRDUDE = avrdude

# Include directories
INCLUDES = -I. -Ilib -Ilib/SPI -Ilib/UART

CXXFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra $(INCLUDES)

TARGET = main

# List all source files
SRCS = main.cpp \
       lib/FloatMega328P_Host.cpp \
       lib/SPI/SPI.cpp \
       lib/UART/UART.cpp

# Generate object file list
OBJS = $(SRCS:.cpp=.o)

all: $(TARGET).hex
	$(SIZE) $(TARGET).elf

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CXX) -mmcu=$(MCU) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

# Flash via Arduino USB bootloader
flash: $(TARGET).hex
	$(AVRDUDE) -c $(PROGRAMMER) -p m328p -P $(PORT) -b $(BAUD) -D -U flash:w:$(TARGET).hex:i

# Read serial output using Python's built-in serial monitor
monitor:
	python -m serial.tools.miniterm $(PORT) $(MONITOR_BAUD)

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex