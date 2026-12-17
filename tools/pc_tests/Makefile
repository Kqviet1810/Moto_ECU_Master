# Biên dịch PC cho lõi firmware (C++11, -Werror) + chạy kiểm thử.
#   make            build dut_runner + unit tests
#   make test       chạy unit test C++ và bộ giả lập ECU độc lập (Python)
SRC := ../../firmware/MotoECU/src
CORE := $(wildcard $(SRC)/core/*.cpp) $(wildcard $(SRC)/protocol/honda/*.cpp) $(wildcard $(SRC)/profiles/*.cpp) \
        $(wildcard $(SRC)/decode/*.cpp) $(wildcard $(SRC)/discovery/*.cpp) $(wildcard $(SRC)/transport/*.cpp) $(wildcard $(SRC)/services/*.cpp) \
        $(wildcard $(SRC)/link/*.cpp) $(wildcard $(SRC)/dev/*.cpp)
STORE := $(wildcard $(SRC)/storage/*.cpp)
CXX ?= g++
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -O1 -pthread -I$(SRC)

all: build/dut_runner build/unit_tests build/link_tests build/device_native build/storage_tests

build:
	mkdir -p build

build/dut_runner: dut_runner.cpp $(CORE) | build
	$(CXX) $(CXXFLAGS) $< $(CORE) -o $@

build/unit_tests: unit_tests.cpp $(CORE) | build
	$(CXX) $(CXXFLAGS) $< $(CORE) -o $@

build/link_tests: link_tests.cpp $(CORE) | build
	$(CXX) $(CXXFLAGS) $< $(CORE) -o $@

build/device_native: device_native.cpp mem_fs.h $(CORE) $(STORE) | build
	$(CXX) $(CXXFLAGS) -D_DEFAULT_SOURCE $< $(CORE) $(STORE) -o $@

build/storage_tests: storage_tests.cpp mem_fs.h $(CORE) $(STORE) | build
	$(CXX) $(CXXFLAGS) $< $(CORE) $(STORE) -o $@

test: all
	./build/unit_tests
	./build/link_tests
	./build/storage_tests
	python3 ../ecu_sim/run_tests.py --dut ./build/dut_runner $(ARGS)

clean:
	rm -rf build
.PHONY: all test clean
