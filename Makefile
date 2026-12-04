CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Iinclude -Ithird_party/compiler_ir/include

SRC := $(wildcard src/*.cpp src/*/*.cpp third_party/compiler_ir/src/*.cpp)
OBJ := $(SRC:%.cpp=build/%.o)

.PHONY: all clean
all: build/cmmc

build/cmmc: $(OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

build/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(OBJ:.o=.d)

clean:
	$(RM) -r build
