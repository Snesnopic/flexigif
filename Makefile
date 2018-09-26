# simple Makefile
MAKEFLAGS += --silent

# compiler settings
CXX = g++
CXXFLAGS  =-O3 -std=c++11 -s -march=native
#CXXFLAGS +=-static
#CXXFLAGS += -ffunction-sections -fdata-sections -Wl,--gc-sections

# input/output
INCLUDES = BinaryInputBuffer.h   GifImage.h   LzwEncoder.h
SRC      = BinaryInputBuffer.cpp GifImage.cpp LzwEncoder.cpp flexiGIF.cpp
LIBS     =
TARGET   = flexiGIF

# rules
.PHONY: default clean rebuild

default: $(TARGET)

$(TARGET): $(SRC) $(INCLUDES)
	$(CXX) $(CXXFLAGS) $(SRC) $(LIBS) -o $@

clean:
	-rm -f $(TARGET)

rebuild: clean $(TARGET)
