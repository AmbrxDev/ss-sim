CXX = g++
CXXFLAGS = -std=c++17 -Wall
LIBS = -lGL -lGLEW -lglfw -lcurl
TARGET = sim

$(TARGET): main.cpp
	$(CXX) $(CXXFLAGS) main.cpp -o $(TARGET) $(LIBS)

clean:
	rm -f $(TARGET)
