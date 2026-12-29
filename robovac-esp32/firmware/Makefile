# Host-side test build. The firmware itself builds with PlatformIO.
CXXFLAGS = -std=c++17 -Wall -Wextra -O1 -g

test: build/test_behaviour
	./build/test_behaviour

build/test_behaviour: test/test_behaviour.cpp src/behaviour.cpp src/behaviour.h src/types.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) test/test_behaviour.cpp src/behaviour.cpp -o $@

clean:
	rm -rf build

.PHONY: test clean
