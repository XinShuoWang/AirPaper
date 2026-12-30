S := firmware/AirPaper/src
B ?= build/host
PYTHON ?= python3
CXXFLAGS ?= -O2
CFLAGS ?= -O2
CXXOPT := -std=c++17 -ffp-contract=off -I$(S) -Itests/support -Wall -Wextra -Werror -pthread $(CXXFLAGS)
RECEIVE := $(S)/receive/archive.cpp $(S)/receive/receiver.cpp $(S)/receive/hooks.cpp
RENDER := $(S)/image/render.cpp $(S)/image/places.cpp
CORE := $(RECEIVE) $(S)/image/jpeg.cpp $(RENDER) $(S)/display/panel.cpp
BOARD := $(S)/app/application.cpp $(S)/board/spi_panel.cpp
CORE_HDR := $(wildcard $(S)/core/*.h)
TJPGD_HDR := $(S)/tjpgd/tjpgd.h $(S)/tjpgd/tjpgdcnf.h
JPEG_HDR := $(CORE_HDR) $(S)/image/jpeg.h $(TJPGD_HDR)
RENDER_HDR := $(CORE_HDR) $(S)/image/render.h $(S)/image/places.h $(S)/image/places_data.h
HDR := $(wildcard $(S)/*/*.h)
DROP_TESTS := $(addprefix $(B)/,drop_test pipeline_test board_test board_debug_test)
# Plain make defaults to test. Unrelated goals can run without the Python helper.
ifneq ($(filter test prepare $(DROP_TESTS),$(if $(MAKECMDGOALS),$(MAKECMDGOALS),test)),)
DROP_KEY := $(shell $(PYTHON) tools/prepare.py --key)
ifeq ($(DROP_KEY),)
$(error Cannot identify ESP32Drop inputs)
endif
endif
DROP_BUILD := $(B)/drop-$(DROP_KEY)
DROP := .work/patched/$(DROP_KEY)/ESP32Drop/src/airdrop/core
DROPINC := -Itests/support/drop_host -I$(DROP) -Wno-unused-function
JPEG := $(S)/image/jpeg.cpp $(B)/tjpgd.o

.PHONY: test sanitize prepare preview clean firmware firmware-debug firmware-panel-check
test: $(B)/board_test $(B)/board_debug_test $(B)/render_test $(B)/archive_test $(B)/jpeg_test $(B)/panel_test $(B)/panel_check_test $(B)/drop_test $(B)/pipeline_test $(B)/preview
	$(B)/archive_test
	$(B)/panel_test
	$(B)/panel_check_test
	$(B)/render_test
	$(B)/drop_test
	$(PYTHON) tests/unit/jpeg_test.py $(B)/jpeg_test
	$(PYTHON) tests/integration/pipeline_test.py $(B)/pipeline_test
	$(PYTHON) tests/board/smoke.py $(B)/board_test $(B)/board_debug_test
	$(PYTHON) tests/integration/frames_test.py $(B)/preview $(B)/board_debug_test

SAN := -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
ifeq ($(shell uname -s),Linux)
SAN += -fno-pie -no-pie
endif
sanitize:
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) B=build/san CXXFLAGS="$(SAN)" CFLAGS="$(SAN)" test

prepare: $(DROP)/ad_airpaper.h

$(DROP)/ad_airpaper.h:
	$(PYTHON) tools/prepare.py
	test -f "$@"

# Keep the public test paths stable, including when switching back to a cached
# dependency version. macOS Make 3.81 cannot distinguish edits in one second.
.PHONY: $(DROP_TESTS)
$(DROP_TESTS): $(B)/%: $(DROP_BUILD)/%
	@test "$@" -ef "$<" || ln -sf "drop-$(DROP_KEY)/$*" "$@"

$(DROP_BUILD):
	mkdir -p $@

$(B):
	mkdir -p $@

$(B)/tjpgd.o: $(S)/tjpgd/tjpgd.c $(TJPGD_HDR) | $(B)
	$(CC) -std=c11 $(CFLAGS) -c $< -o $@

$(B)/jpeg_test: tests/unit/jpeg_test.cpp $(JPEG) $(JPEG_HDR) | $(B)
	$(CXX) $(CXXOPT) $< $(JPEG) -o $@

$(B)/archive_test: tests/unit/archive_test.cpp $(S)/receive/archive.cpp $(S)/receive/archive.h $(S)/core/limits.h | $(B)
	$(CXX) $(CXXOPT) $< $(S)/receive/archive.cpp -o $@

$(B)/panel_test: tests/unit/panel_test.cpp tests/support/fake_panel.h $(S)/display/panel.cpp $(S)/display/panel.h $(S)/core/layout.h | $(B)
	$(CXX) $(CXXOPT) $< $(S)/display/panel.cpp -o $@

$(B)/panel_check_test: tests/board/panel_check.cpp firmware/AirPaper/AirPaper.ino $(wildcard tests/board/*.h tests/support/fake_panel.h) $(S)/display/panel.cpp $(HDR) | $(B)
	$(CXX) $(CXXOPT) -Itests/board -DARDUINO_ARCH_ESP32 -DCONFIG_IDF_TARGET_ESP32S3=1 -DBOARD_HAS_PSRAM -DAIRPAPER_PANEL_CHECK=1 $< $(S)/display/panel.cpp -o $@

$(DROP_BUILD)/drop_test: tests/integration/drop_test.cpp tests/support/drop_host/miniz.h | $(DROP_BUILD) prepare
	$(CXX) $(CXXOPT) $(DROPINC) $< -lz -o $@

$(DROP_BUILD)/pipeline_test: tests/integration/pipeline_test.cpp $(CORE) $(HDR) tests/support/fake_panel.h $(B)/tjpgd.o tests/support/drop_host/miniz.h | $(DROP_BUILD) prepare
	$(CXX) $(CXXOPT) $(DROPINC) $< $(CORE) $(B)/tjpgd.o -lz -o $@

$(B)/preview: tools/preview.cpp $(JPEG) $(RENDER) $(JPEG_HDR) $(RENDER_HDR) | $(B)
	$(CXX) $(CXXOPT) $< $(JPEG) $(RENDER) -o $@

preview: $(B)/preview
	$< "$(IMAGE)" "$(B)/preview.ppm"

firmware:
	bash tools/board.sh build

firmware-debug:
	bash tools/board.sh build-debug

firmware-panel-check:
	bash tools/board.sh build-panel-check

clean:
	rm -rf build .work/patched

$(B)/render_test: tests/unit/render_test.cpp $(RENDER) $(RENDER_HDR) | $(B)
	$(CXX) $(CXXOPT) $< $(RENDER) -o $@

$(DROP_BUILD)/board_debug_test: BOARD_FLAGS := -DAIRPAPER_NO_PANEL=1
$(DROP_BUILD)/board_test $(DROP_BUILD)/board_debug_test: firmware/AirPaper/AirPaper.ino $(wildcard tests/board/*.cpp tests/board/*.h tests/board/*/*.h) $(CORE) $(BOARD) $(HDR) $(B)/tjpgd.o tests/support/drop_host/miniz.h | $(DROP_BUILD) prepare
	$(CXX) $(CXXOPT) $(DROPINC) -Itests/board -isystem $(DROP)/../.. -DARDUINO_ARCH_ESP32 -DCONFIG_IDF_TARGET_ESP32S3=1 -DBOARD_HAS_PSRAM $(BOARD_FLAGS) tests/board/smoke.cpp $(CORE) $(BOARD) $(B)/tjpgd.o -o $@

.PHONY: reference
STYLE := $(SR)/software/examples/epd37-jd7601/components/image_style
reference: | $(B)
	test -f "$(STYLE)/image_style.h"
	for src in image_style image_style_low_noise image_style_experimental; do \
	    $(CC) -O2 -ffp-contract=off -c "$(STYLE)/$$src.c" -o "$(B)/$$src.o" || exit 1; \
	done
	$(CXX) $(CXXOPT) -I"$(STYLE)" tests/integration/natural_reference.cpp $(RENDER) $(B)/image_style*.o -o $(B)/reference
	$(B)/reference
