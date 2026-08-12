# 1. Configuration
MCU = atmega328p
F_CPU = 16000000UL
PROGRAMMER = usbasp
TARGET = main

# 2. Tools
CC = avr-g++
OBJCOPY = avr-objcopy
AVRDUDE = avrdude

# 3. Flags
# -fno-exceptions and -fno-rtti are vital for bare-metal C++ to save memory
CFLAGS = -Wall -Os -DF_CPU=$(F_CPU) -mmcu=$(MCU) -fno-exceptions -fno-rtti

# 4. Automatically find all .cpp files and convert their names to .o
SRCS = $(wildcard *.cpp)
OBJS = $(SRCS:.cpp=.o)

# 5. Build Rules
all: $(TARGET).hex

# Link all object files into the final .elf
$(TARGET).elf: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Pattern rule: How to turn any .cpp file into a .o file
%.o: %.cpp
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -j .text -j .data -O ihex $< $@

# Deployment
flash: $(TARGET).hex
	$(AVRDUDE) -c $(PROGRAMMER) -p $(MCU) -U flash:w:$<:i

clean:
	rm -f *.o *.elf *.hex