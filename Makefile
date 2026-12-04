CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
INCLUDES := -Iinclude -Ithird_party/compiler_ir/include
BUILD ?= build

SRC := $(wildcard src/*.cpp src/*/*.cpp third_party/compiler_ir/src/*.cpp)
OBJ := $(SRC:%.cpp=$(BUILD)/%.o)
FRONTEND := $(filter $(BUILD)/src/lexer/% $(BUILD)/src/parser/%,$(OBJ))

.PHONY: all test clean
all: $(BUILD)/cmmc

$(BUILD)/cmmc: $(OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/test_frontend: $(BUILD)/tests/test_frontend.o $(FRONTEND)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: $(BUILD)/cmmc $(BUILD)/test_frontend
	$(BUILD)/test_frontend
	python3 tests/verify.py $(BUILD)/cmmc

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(INCLUDES) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(OBJ:.o=.d) $(BUILD)/tests/test_frontend.d

clean:
	$(RM) -r $(BUILD)
