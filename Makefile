CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pthread -Iinclude
BIN = bin

all: demo bench test

demo: $(BIN)/demo
	./$(BIN)/demo

bench: $(BIN)/benchmark
	./$(BIN)/benchmark

test: $(BIN)/tests
	./$(BIN)/tests

$(BIN)/demo: src/main.cpp include/ThreadPool.hpp | $(BIN)
	$(CXX) $(CXXFLAGS) src/main.cpp -o $(BIN)/demo

$(BIN)/benchmark: benchmark/benchmark.cpp include/ThreadPool.hpp | $(BIN)
	$(CXX) $(CXXFLAGS) benchmark/benchmark.cpp -o $(BIN)/benchmark

$(BIN)/tests: tests/tests.cpp include/ThreadPool.hpp | $(BIN)
	$(CXX) $(CXXFLAGS) tests/tests.cpp -o $(BIN)/tests

$(BIN):
	mkdir -p $(BIN)

race-check: $(BIN)/tests
	valgrind --tool=helgrind ./$(BIN)/tests

clean:
	rm -rf $(BIN)

.PHONY: all demo bench test race-check clean
