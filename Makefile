CXX      := clang++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude
TARGET   := build_cache
SRCS     := src/graph.cpp src/lru_cache.cpp src/build_cache.cpp src/main.cpp
OBJDIR   := build/obj

OBJS := $(patsubst src/%.cpp,$(OBJDIR)/%.o,$(SRCS))

.PHONY: all clean debug

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(OBJDIR)/%.o: src/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

debug: CXXFLAGS := -std=c++17 -g -O0 -Wall -Wextra -Iinclude
debug: $(TARGET)

clean:
	rm -rf $(OBJDIR) $(TARGET)
