# Cross-platform Makefile for Horror Zombie FPP Shooter
ifeq ($(OS),Windows_NT)
    CXX := g++
    CXXFLAGS := -std=c++11 -O2 -Wall -Wextra -DFREEGLUT_STATIC
    LDFLAGS := -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static-libgcc -static-libstdc++
    TARGET := horror_fps.exe
else
    CXX := g++
    CXXFLAGS := -std=c++11 -O2 -Wall -Wextra
    LDFLAGS := -lglut -lGL -lGLU -lm
    TARGET := horror_fps
endif

HEADERS := audio.h textures.h levels.h weapons.h zombies.h

all: $(TARGET)

$(TARGET): main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) main.cpp -o $(TARGET) $(LDFLAGS)

clean:
ifeq ($(OS),Windows_NT)
	del /Q $(TARGET) 2>NUL || exit 0
else
	rm -f $(TARGET)
endif
