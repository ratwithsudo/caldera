BUILD := build
VERSION := 0.0.1

.PHONY: all run test clean

all:
	cmake -S . -B $(BUILD) -G Ninja -DCALDERA_VERSION=$(VERSION)
	cmake --build $(BUILD)

run: all
	./$(BUILD)/caldera

test: all
	./$(BUILD)/grid_test

clean:
	rm -rf $(BUILD)
