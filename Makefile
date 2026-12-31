# Desktop build. The same lib/ folders go into the ESP32 firmware.
CXX ?= clang++
CXXFLAGS ?= -O2 -g
REQUIRED = -std=c++17 -Wall -Wextra -Ilib/core -Ilib/render -Ilib/maps -Ilib/app -Ilib/sources -Itest -MMD -MP
B = build
LIB = $(patsubst %.cpp,$(B)/%.o,$(wildcard lib/*/*.cpp))
PORT ?= 8032

.PHONY: all test png sim extract maps clean
TESTS = $(B)/test_core $(B)/test_live $(B)/test_app $(B)/test_golden
all: $(B)/sim $(B)/render_png $(TESTS)

test: $(TESTS)
	$(B)/test_core
	$(B)/test_live
	$(B)/test_app
	@mkdir -p $(B)/mismatch
	$(B)/test_golden test/golden $(B)/mismatch

png: $(B)/render_png
	@mkdir -p $(B)/png
	$(B)/render_png $(B)/png

sim: $(B)/sim
	$(B)/sim $(PORT)

extract:
	node tools/extract.mjs

maps:
	node tools/build_maps.mjs

clean:
	rm -rf $(B)

$(B)/sim: $(B)/desktop/sim.o $(LIB)
$(B)/render_png: $(B)/desktop/render_png.o $(B)/desktop/png.o $(LIB)
$(B)/test_core: $(B)/test/test_core.o $(LIB)
$(B)/test_app: $(B)/test/test_app.o $(LIB)
$(B)/test_live: $(B)/test/test_live.o $(LIB)
$(B)/test_golden: $(B)/test/test_golden.o $(B)/desktop/png.o $(LIB)
$(B)/sim $(B)/render_png $(TESTS):
	$(CXX) $^ $(LDFLAGS) -pthread -o $@

$(B)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(REQUIRED) $(CXXFLAGS) -c $< -o $@

-include $(shell find $(B) -name '*.d' 2>/dev/null)
