# Початковий стан: покриття string_scan.hpp ІСНУЮЧИМИ тестами проєкту (підмножина з 7 файлів).
# Збирати поза репозиторієм:  mkdir -p /tmp/baseline && cp baseline/Makefile /tmp/baseline && cd /tmp/baseline && make -j3
ROOT ?= $(abspath $(CURDIR)/../json)
CXX ?= g++
CXXFLAGS := -std=c++17 -O0 -g --coverage -I$(ROOT)/include -I$(ROOT)/tests/thirdparty/doctest -I$(ROOT)/tests/src -DDOCTEST_CONFIG_SUPER_FAST_ASSERTS -DJSON_TEST_KEEP_MACROS -DJSON_TEST_USING_MULTIPLE_HEADERS=1
TESTS := class_lexer class_parser stream-bulk-scan serialization binary_utf8_strict binary_utf8_error_handler deserialization
OBJS := unit_main.o $(addprefix unit-,$(addsuffix .o,$(TESTS)))
all: baseline_tests
unit_main.o: $(ROOT)/tests/src/unit.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
unit-%.o: $(ROOT)/tests/src/unit-%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
baseline_tests: $(OBJS)
	$(CXX) --coverage $(OBJS) -o $@
