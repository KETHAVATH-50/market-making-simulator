CXXFLAGS ?= -std=c++20 -O3 -Wall -Wextra -Wpedantic
ARGS ?=
.PHONY: all demo test clean
all: build/simulate
build results:
	mkdir -p $@
build/simulate: src/simulate.cpp src/strategy.hpp $(wildcard include/*.hpp) | build
	$(CXX) $(CXXFLAGS) -Iinclude $< -o $@
build/unit: tests/unit.cpp src/strategy.hpp $(wildcard include/*.hpp) | build
	$(CXX) $(CXXFLAGS) -Iinclude -Isrc $< -o $@
demo: build/simulate | results
	./build/simulate $(ARGS)
	python3 tools/report.py
test: build/unit build/simulate
	./build/unit
	python3 tests/reconcile.py
clean:
	rm -rf build
