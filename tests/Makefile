# Host tests for the ESPN parser and the saved Wi-Fi network list. Needs g++
# and the ArduinoJson single header next to this file (ArduinoJson.h, version
# 7.4.3 to match ESPHome).
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O1 -Wall -Wextra -I../components/gameday -I.
# Link the GCC runtime in on Windows. Git Bash puts its own older
# libstdc++-6.dll ahead of the compiler's on PATH, and the mismatched
# runtime faults on the first ifstream.
ifeq ($(OS),Windows_NT)
LDFLAGS += -static
endif

all: build/test_parse build/test_networks
	./build/test_parse
	./build/test_networks

TESTS = test_parse.cpp golden_football.cpp test_set.cpp test_alerts.cpp test_bets.cpp test_watch.cpp test_players.cpp test_mlbstats.cpp test_hockeytech.cpp test_split.cpp test_layout.cpp test_props.cpp test_apps.cpp test_f1.cpp test_app_f1.cpp test_app_golf.cpp test_app_nascar.cpp test_board_anim.cpp test_markets.cpp test_markets_app.cpp test_creators.cpp test_flights.cpp test_plane_art.cpp test_logo_decode.cpp test_pictures.cpp test_field.cpp test_weather.cpp test_app_polls.cpp test_request_size.cpp test_landmarks.cpp test_sky.cpp test_boot_brand.cpp test_ticker.cpp test_live_parts.cpp test_arcade.cpp test_turns.cpp
SRCS = $(TESTS) ../components/gameday/espn_parse.cpp ../components/gameday/box_score.cpp ../components/gameday/sport_baseball.cpp ../components/gameday/sport_soccer.cpp ../components/gameday/sport_basketball.cpp ../components/gameday/sport_hockey.cpp ../components/gameday/sport_golf.cpp ../components/gameday/sport_racing.cpp ../components/gameday/source_mlbstats.cpp ../components/gameday/source_hockeytech.cpp ../components/gameday/f1.cpp ../components/gameday/f1_parse.cpp ../components/gameday/app_f1.cpp ../components/gameday/source_markets.cpp ../components/gameday/app_markets.cpp ../components/gameday/flights.cpp ../components/gameday/app_flights.cpp ../components/gameday/plane_art.cpp ../components/gameday/scene.cpp ../components/gameday/course_scene.cpp ../components/gameday/field.cpp ../components/gameday/weather.cpp ../components/gameday/weather_art.cpp ../components/gameday/app_weather.cpp ../components/gameday/app_board.cpp ../components/gameday/landmarks.cpp ../components/gameday/sky.cpp ../components/gameday/track.cpp ../components/gameday/racing_view.cpp ../components/gameday/creators.cpp ../components/gameday/app_creators.cpp

# The connect card's QR encoder, in C
QR_OBJ = build/qrcodegen.o
$(QR_OBJ): ../components/gameday/qrcodegen.c ../components/gameday/qrcodegen.h
	@mkdir -p build
	$(CC) -O1 -Wall -Wextra -c $< -o $@

build/test_parse: $(SRCS) $(QR_OBJ) $(wildcard ../components/gameday/*.h) $(wildcard ../components/crash_report/*.h) ../components/panel_layout/layouts.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) $(QR_OBJ) -o $@ $(LDFLAGS)

build/test_networks: test_networks.cpp ../components/saved_networks/network_list.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -I../components/saved_networks test_networks.cpp -o $@ $(LDFLAGS)

# Not in all: palette PNGs through a firmware build's pngle
# PNGLE_DIR names one; LOGO_DIR=<dir> decodes real marks too
PNGLE_DIR ?= $(firstword $(wildcard ../firmware/.esphome/pio_components/idf/*/kikuchan98/pngle/src))
png: build/test_logo_png
	./build/test_logo_png
build/test_logo_png: test_logo_png.cpp logo_png.h ../components/gameday/logo_decode.h ../components/gameday/logo_icon.h
	@mkdir -p build
	@test -n "$(PNGLE_DIR)" || (echo "No pngle: build the firmware once or set PNGLE_DIR" && false)
	$(CC) -O1 -w -I$(PNGLE_DIR) -c $(PNGLE_DIR)/pngle.c -o build/pngle.o
	$(CC) -O1 -w -I$(PNGLE_DIR) -c $(PNGLE_DIR)/miniz.c -o build/miniz.o
	$(CXX) $(CXXFLAGS) -I$(PNGLE_DIR) test_logo_png.cpp build/pngle.o build/miniz.o -o $@ $(LDFLAGS)

# Not part of `all`: replays a folder of recorded single-event documents
# (`.../scoreboard/<event id>`, named ev_<id>_<UTC time>.json) through the
# parse, text and splash code and reports failures and odd splashes.
#   make replay && ./build/replay <folder> <sport: 1 baseball, 2 basketball, 3 hockey, 4 soccer> [name prefix]
replay: build/replay

build/replay: replay.cpp $(filter-out $(TESTS),$(SRCS)) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) replay.cpp $(filter-out $(TESTS),$(SRCS)) -o $@ $(LDFLAGS)

# Not part of `all`: Weather's scene per frame, painted whole
# against its kept still layer, in microseconds on this machine
#   make bench
bench: build/bench_sky
	./build/bench_sky

build/bench_sky: bench_sky.cpp $(QR_OBJ) $(filter-out $(TESTS),$(SRCS)) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) bench_sky.cpp $(QR_OBJ) $(filter-out $(TESTS),$(SRCS)) -o $@ $(LDFLAGS)

# Not part of `all`: review images of the panel's screens
#   make review            writes build/review/*.gif and *.png (REVIEW_DIR to move it)
#   REVIEW_FONTS=<dir>     spleen BDFs: labels drawn as on the panel
#   REVIEW_ONLY=<kind>     one kind: field, map, planes, wide, ticker, sky,
#                          flights, boot, weather, f1, markets, golf,
#                          nascar, course (Golf's and NASCAR's
#                          celebrations), creators, wxscene (Weather's
#                          Now card in each weather), wxpages (its
#                          other pages in each hazard and band), or a play
REVIEW_DIR ?= build/review
REVIEW_BIN = build/review_gifs
REVIEW_HDRS = gif_write.h png_write.h scene_render.h field_render.h review_field.h review_map.h review_ticker.h \
	ticker_render.h land_set.h boot_render.h review_boot.h review_apps.h
review: $(REVIEW_BIN)
	@mkdir -p $(REVIEW_DIR)
	./$(REVIEW_BIN) $(REVIEW_DIR) $(REVIEW_ONLY)

$(REVIEW_BIN): review.cpp $(REVIEW_HDRS) $(QR_OBJ) $(filter-out $(TESTS),$(SRCS)) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) review.cpp $(QR_OBJ) $(filter-out $(TESTS),$(SRCS)) -o $@ $(LDFLAGS)

# Not part of `all`: the scoreboard page as the panel draws it. An ESPHome
# host build of firmware/pages/gameday-live.yaml with real LVGL, the
# firmware's fonts and its board_draw and area_draw, fed from fixtures/
# (board_host/make_config.py says what stands in for the panel). Writes
# <shot>_<w>x<h>.png, or .gif for an animated shot, 4x with LED gaps.
# Needs ESPHome (the version build.yml pins) and network for its first run.
#   make board                     every shot at every size into build/board
#   BOARD_DIR=<dir>                somewhere else
#   BOARD_SHOTS="football clock"   some shots; BOARD_SIZES likewise
ESPHOME ?= esphome
BOARD_DIR ?= build/board
BOARD_SIZES ?= 64x64 128x64 192x64 256x64 128x128
BOARD_SHOTS ?= football football_pre baseball baseball_final basketball basketball_final hockey soccer \
	touchdown touchdown_anim field_goal baseball_run goal clock golf racing ticker area_clock area_scores area_team
BOARD_BIN = build/board_host/.esphome/build/board-host/.pioenvs/board-host/program
board:
	python3 board_host/make_config.py build/board_host
	$(ESPHOME) compile build/board_host/board.yaml
	@mkdir -p $(BOARD_DIR)
	@for size in $(BOARD_SIZES); do for shot in $(BOARD_SHOTS); do \
		BOARD_W=$${size%x*} BOARD_H=$${size#*x} BOARD_SHOT=$$shot BOARD_OUT=$(abspath $(BOARD_DIR)) \
			./$(BOARD_BIN) || exit 1; \
	done; done

# Not part of `all`: the memory each ESPN read takes, as JSON for
# scripts/size_budget.py (CI's budget check, firmware/budget.json).
#   make heap              writes build/heap.json and prints it
heap: build/heap_budget
	./build/heap_budget > build/heap.json
	cat build/heap.json

build/heap_budget: heap_budget.cpp $(filter-out $(TESTS),$(SRCS)) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) heap_budget.cpp $(filter-out $(TESTS),$(SRCS)) -o $@ $(LDFLAGS)

# Not part of `all`: fuzzing. fuzz_espn runs mutated ESPN documents through
# every parser, the text code and the finals rotation; fuzz_set runs mutated
# set requests through the device page's parser. Both build with the address
# and undefined behavior sanitizers, seeded from fixtures/ (fuzz_seeds.cpp).
# With clang's libFuzzer the run is coverage guided; without it (g++, Apple
# clang) fuzz_main.cpp mutates at random. A crash leaves its input in
# build/crash-* (libFuzzer: timeout-*, oom-* or leak-* for those failures);
# `./build/fuzz_espn build/crash-...` replays it.
#   make fuzz              about a minute, as CI runs it
#   make fuzz-long         30 minutes a target (FUZZ_LONG_TIME seconds)
FUZZ_CXX ?= $(shell command -v clang++ >/dev/null 2>&1 && echo clang++ || echo $(CXX))
FUZZ_TIME ?= 30
FUZZ_LONG_TIME ?= 1800
FUZZ_CXXFLAGS = -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined \
	-fno-sanitize-recover=all -D_GLIBCXX_ASSERTIONS -I../components/gameday -I.
LIBFUZZER := $(shell echo 'extern "C" int LLVMFuzzerTestOneInput(const unsigned char *, unsigned long) { return 0; }' | \
	$(FUZZ_CXX) -x c++ -fsanitize=fuzzer - -o /dev/null 2>/dev/null && echo yes)
ifeq ($(LIBFUZZER),yes)
FUZZ_ENGINE = -fsanitize=fuzzer
FUZZ_DEPS =
else
FUZZ_ENGINE = fuzz_main.cpp
FUZZ_DEPS = fuzz_main.cpp
endif
PARSER_SRCS = $(filter-out $(TESTS),$(SRCS))
FUZZ_RUN = -max_total_time=$(FUZZ_TIME) -timeout=10 -rss_limit_mb=2048 -artifact_prefix=build/ -print_final_stats=1

build/fuzz_espn: fuzz_espn.cpp $(FUZZ_DEPS) $(PARSER_SRCS) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(FUZZ_CXX) $(FUZZ_CXXFLAGS) $(FUZZ_ENGINE) fuzz_espn.cpp $(PARSER_SRCS) -o $@

build/fuzz_set: fuzz_set.cpp $(FUZZ_DEPS) $(PARSER_SRCS) $(wildcard ../components/gameday/*.h) ../components/panel_layout/layouts.h
	@mkdir -p build
	$(FUZZ_CXX) $(FUZZ_CXXFLAGS) $(FUZZ_ENGINE) fuzz_set.cpp $(PARSER_SRCS) -o $@

build/fuzz_seeds: fuzz_seeds.cpp $(PARSER_SRCS) $(wildcard ../components/gameday/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) fuzz_seeds.cpp $(PARSER_SRCS) -o $@ $(LDFLAGS)

build/seeds/.done: build/fuzz_seeds $(wildcard fixtures/*.json)
	rm -rf build/seeds
	./build/fuzz_seeds fixtures build/seeds/espn build/seeds/set
	@touch $@

fuzz: build/fuzz_espn build/fuzz_set build/seeds/.done
	@echo "Fuzzing with $(if $(LIBFUZZER),libFuzzer,fuzz_main.cpp) ($(FUZZ_CXX))"
	@mkdir -p build/corpus/espn build/corpus/set
	./build/fuzz_espn $(FUZZ_RUN) -dict=fuzz_espn.dict build/corpus/espn build/seeds/espn
	./build/fuzz_set $(FUZZ_RUN) -dict=fuzz_set.dict build/corpus/set build/seeds/set

fuzz-long:
	$(MAKE) fuzz FUZZ_TIME=$(FUZZ_LONG_TIME)

# Not part of `all`: unit checks under ASan and UBSan.
# Apple clang's ASan won't start: SANITIZE=undefined.
SANITIZE ?= address,undefined
SAN_CXXFLAGS = -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=$(SANITIZE) -fno-sanitize-recover=all \
	-D_GLIBCXX_ASSERTIONS -I../components/gameday -I.
build/test_parse_san: $(SRCS) $(QR_OBJ) $(wildcard ../components/gameday/*.h) $(wildcard ../components/crash_report/*.h) ../components/panel_layout/layouts.h
	@mkdir -p build
	$(FUZZ_CXX) $(SAN_CXXFLAGS) $(SRCS) $(QR_OBJ) -o $@

sanitize: build/test_parse_san
	./build/test_parse_san

clean:
	rm -rf build
.PHONY: png review board all clean replay heap fuzz fuzz-long sanitize bench
