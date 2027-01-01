# Desktop build. The same lib/ folders go into the ESP32 firmware.
CXX ?= clang++
CXXFLAGS ?= -O2 -g
REQUIRED = -std=c++17 -Wall -Wextra -Ilib/core -Ilib/render -Ilib/maps -Ilib/modes -Ilib/app -Ilib/sources -Itest -MMD -MP
B = build
LIB = $(patsubst %.cpp,$(B)/%.o,$(wildcard lib/*/*.cpp lib/modes/*/*.cpp))
PORT ?= 8032

.PHONY: all test approve png gif sim extract maps zones clean
TESTS = $(B)/test_core $(B)/test_sky $(B)/test_live $(B)/test_app $(B)/test_saving $(B)/test_modes $(B)/test_golden $(B)/test_pictures
all: $(B)/sim $(B)/render_png $(B)/record_tour $(TESTS)

test: $(TESTS)
	$(B)/test_core
	$(B)/test_sky
	$(B)/test_live
	$(B)/test_app
	$(B)/test_saving
	@rm -rf $(B)/mismatch && mkdir -p $(B)/mismatch
	$(B)/test_modes test/golden_modes $(B)/mismatch
	$(B)/test_golden test/golden $(B)/mismatch
	$(B)/test_pictures test/pictures $(B)/mismatch

# Accepts how our own drawings look now. Look at build/approved before committing.
approve: $(B)/test_pictures
	@mkdir -p $(B)/approved
	$(B)/test_pictures test/pictures $(B)/approved approve

png: $(B)/render_png
	@mkdir -p $(B)/png
	$(B)/render_png $(B)/png

# The tour in the README. Needs ffmpeg.
gif: $(B)/record_tour
	$(B)/record_tour | ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 768x192 -r 10 -i - \
	  -vf "split[a][b];[a]palettegen=max_colors=128[p];[b][p]paletteuse=dither=none:diff_mode=rectangle" docs/tour.gif

sim: $(B)/sim
	$(B)/sim $(PORT)

extract:
	node tools/extract.mjs
	node tools/extract_modes.mjs

# The time zones are matched to the airports by position, so always both.
maps:
	node tools/build_maps.mjs
	node tools/build_zones.mjs

zones:
	node tools/build_zones.mjs

clean:
	rm -rf $(B)

$(B)/sim: $(B)/desktop/sim.o $(LIB)
$(B)/render_png: $(B)/desktop/render_png.o $(B)/desktop/png.o $(LIB)
$(B)/record_tour: $(B)/desktop/record_tour.o $(LIB)
$(B)/test_core: $(B)/test/test_core.o $(LIB)
$(B)/test_sky: $(B)/test/test_sky.o $(LIB)
$(B)/test_app: $(B)/test/test_app.o $(LIB)
$(B)/test_saving: $(B)/test/test_saving.o $(LIB)
$(B)/test_modes: $(B)/test/test_modes.o $(B)/desktop/png.o $(LIB)
$(B)/test_live: $(B)/test/test_live.o $(LIB)
$(B)/test_golden: $(B)/test/test_golden.o $(B)/desktop/png.o $(LIB)
$(B)/test_pictures: $(B)/test/test_pictures.o $(B)/desktop/png.o $(LIB)
$(B)/sim $(B)/render_png $(B)/record_tour $(TESTS):
	$(CXX) $^ $(LDFLAGS) -pthread -o $@

$(B)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(REQUIRED) $(CXXFLAGS) -c $< -o $@

-include $(shell find $(B) -name '*.d' 2>/dev/null)
