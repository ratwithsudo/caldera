BUILD := build

.PHONY: all run test clean

all:
	cmake -S . -B $(BUILD) -G Ninja
	cmake --build $(BUILD)

run: all
	./$(BUILD)/caldera

test: all
	./$(BUILD)/grid_test

clean:
	rm -rf $(BUILD)
