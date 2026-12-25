CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pthread -Iinclude
TARGET = dreamfs_server
SRCS = $(wildcard src/*.cpp)
OBJS = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(TARGET)

# SIMPLE EXPLANATION OF THIS FILE:
# - What it does: Automates compiling your C++ files into the dreamfs_server binary.
# - CXX = g++: Which compiler to use.
# - CXXFLAGS: Compiler rules:
#     -std=c++17 = use C++17 features
#     -O2        = basic speed optimization
#     -Wall -Wextra = show helpful warnings (good habit before viva)
#     -pthread   = enable threads (needed for our 1 worker thread later)
#     -Iinclude  = look inside include/ when someone writes #include "binary_format.hpp"
# - TARGET: Name of the final executable.
# - SRCS / OBJS: Automatically finds all .cpp files in src/ and maps each one
#   to a .o (compiled object) file.
# - all: Builds the target; src/%.o compiles one .cpp into one .o.
# - clean: Deletes compiled .o files and the binary so you can rebuild fresh.