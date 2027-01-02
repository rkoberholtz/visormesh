# VisorMesh Palm client.
#
#   make           build build/visormesh.prc (in Docker if the toolchain isn't installed)
#   make rom       build build/VMUpdater.prc, which writes the app into the SB-LoRa's flash
#   make test      run the host-side tests
#   make install   install the .prc over the USB cradle (press HotSync when asked)
#   make install-rom   the same for the module updater
#   make replay    run the bridge's frame capture through the parsers (CAPTURE=file)
#   make shots     fetch screenshots taken on the Visor into build/shots/ (HotSync)
#   make editor    copy the SDK headers to .sdk/ and write compile_flags.txt for clangd
#   make clean

APP     = visormesh
NAME    = VisorMesh
CREATOR = VMsh

SRCS = src/main.c src/app.c src/home_form.c src/convo_form.c src/node_form.c src/channel_form.c src/convos.c src/protocol.c src/sha256.c src/transport_srm.c src/transport_sb.c src/sb_uart.c src/session.c src/request.c src/settings.c src/presets.c src/contacts.c src/contacts_form.c src/contact_form.c src/heard.c src/remote_fmt.c src/remote.c src/remote_form.c src/messages.c src/channels.c src/preview_form.c src/ui/draw.c src/ui/text.c src/ui/rowlist.c src/ui/title.c src/ui/fontmetrics.c src/ui/field_font.c src/ports.c src/sounds.c src/mutes.c src/scopes.c src/scope_proto.c src/map_geo.c src/map_form.c src/ui/emoji.c src/bgcheck.c src/pins.c src/shots.c src/db.c src/reaction_fmt.c src/reactions.c src/rxpath.c src/msg_menu.c src/protocol2.c src/info_fmt.c src/screen_fmt.c src/entropy.c src/stats_form.c src/sb_flash.c src/sb_pins.c src/sb_test.c src/packets_form.c src/trace_form.c src/blocks.c src/beam.c src/beam_rx.c src/stale.c src/convo_extra.c src/neigh.c src/mcoimg.c src/mco_view.c src/greys.c src/mco4.c src/mco4_draw.c src/mco4_enc.c src/mcotxt.c src/sketch_form.c src/share_form.c src/sq1.c src/sq1_roll.c src/sq1_view.c src/msg_keep.c src/contact_find.c src/map_vec.c src/map_scale.c src/batt_level.c src/battery.c src/msg_delete.c src/text_find.c src/search_form.c src/sys_find.c src/msg_copy.c src/new_nodes.c src/auto_add.c src/pos_fmt.c src/position.c src/name_fmt.c src/names.c src/store.c src/drafts.c src/outbox.c src/echo.c src/passwords.c src/login_form.c src/batt_log.c src/batt_graph.c src/batt_form.c src/song_strip.c src/song_form.c src/fresh.c src/ui/rowflash.c
OBJS = $(SRCS:src/%.c=build/%.o)

# The database version, for the module's installer to tell newer from older:
# VERSION in the .rcp as major * 10000 + minor * 100 + patch ("0.2" is 200).
VERNUM := $(shell sed -n 's/^VERSION ID 1 "\([0-9.]*\)".*/\1/p' resources/$(APP).rcp | awk -F. '{ print $$1 * 10000 + $$2 * 100 + $$3 }')

# What About adds to the version when this isn't a release: " dev 39f39c4"
$(shell sh tools/build_label.sh)

# The SB-LoRa module's flash (see ../hardware/sb-lora/rev2/design-notes.md): the installer
# goes into the image with the app, and the image into the updater.
INSTALLER_SRCS = module/installer.c module/install_core.c
UPDATER_SRCS   = module/updater.c module/rom_write.c src/sb_flash.c
# The basic world map for the module. Kept in the repo: `make world-map` needs Natural Earth's data and Shapely.
WORLD_MAP      = resources/VisorMeshWorld.pdb
MODULE_DEPS    = $(INSTALLER_SRCS) $(UPDATER_SRCS) module/*.h module/*.rcp module/*.def src/hs_card.h src/sb_flash.h src/sb_uart.h src/sections.h tools/make_rom.py $(WORLD_MAP)

CC      = m68k-palmos-gcc
CFLAGS  = -palmos3.5 $(OPT) -Wall -Isrc
OPT     = -O2
# Code that waits on the user or the radio, or reads one short message, is built
# for size, as segments hold 32 KB. Not drawing, pictures, the map, the module's
# link, lists or anything that runs without globals.
SMALL = node_form channel_form contact_form settings presets remote_form ports sounds mutes scopes stats_form \
        sb_test trace_form blocks beam stale share_form battery msg_delete msg_copy msg_menu auto_add preview_form \
        protocol2 mco4 reaction_fmt reactions scope_proto remote remote_fmt pos_fmt position name_fmt names \
        store drafts outbox echo passwords login_form batt_log batt_graph batt_form greys fresh \
        song_strip song_form sq1_view
PILRC   = pilrc

# pilot-link built from source into ~/.local (see README). On macOS the
# cradle is "usb:"; on Linux with the visor driver it's /dev/ttyUSB1.
PILOT_XFER ?= $(firstword $(wildcard $(HOME)/.local/bin/pilot-xfer) pilot-xfer)
PORT       ?= usb:

DOCKER_IMAGE = visormesh-palm
DOCKER_RUN   = docker run --rm --platform linux/amd64 -v "$(CURDIR)":/src -w /src $(DOCKER_IMAGE)

.DEFAULT_GOAL := all

# Runs the bridge's frame capture through the app's parsers (tests/replay.c), on the host.
CAPTURE ?= $(or $(TMPDIR),/tmp)/visor_frames.txt
replay:
	mkdir -p build && cc -std=c99 -Wall -Wextra -o build/replay tests/replay.c src/protocol.c src/protocol2.c src/remote_fmt.c src/scope_proto.c src/sha256.c
	build/replay $(CAPTURE)

ifeq ($(shell command -v $(CC) 2>/dev/null),)

# Only start Docker when something changed: the .prc depends on the sources,
# so an install of an up-to-date build doesn't need the toolchain at all.
all: build/$(APP).prc

build/$(APP).prc: $(SRCS) src/*.h src/ui/*.h resources/$(APP).rcp resources/smallfont.nfnt resources/largefont.nfnt resources/emoji.bin $(APP).def build/build_label.h
	$(MAKE) image
	$(DOCKER_RUN) make all

rom: build/VMUpdater.prc

build/VMUpdater.prc: build/$(APP).prc $(MODULE_DEPS)
	$(MAKE) image
	$(DOCKER_RUN) make rom

test: image
	$(DOCKER_RUN) make $@

image:
	docker build --platform linux/amd64 -q -t $(DOCKER_IMAGE) . >/dev/null

else

all: build/$(APP).prc

$(SMALL:%=build/%.o): OPT = -Os

build/app.o: build/build_label.h
build/app.o: CFLAGS += -Ibuild

build/%.o: src/%.c src/*.h src/ui/*.h | build
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Extra code segments (see src/sections.h): multigen turns visormesh.def into a
# stub and a linker script that place section vmcode2 in its own code resource.
build/$(APP)-sections.s build/$(APP)-sections.ld: $(APP).def | build
	m68k-palmos-multigen -b build/$(APP)-sections $(APP).def

build/$(APP)-sections.o: build/$(APP)-sections.s
	$(CC) -c $< -o $@

build/$(APP): $(OBJS) build/$(APP)-sections.o build/$(APP)-sections.ld
	$(CC) $(CFLAGS) -o $@ $(OBJS) build/$(APP)-sections.o build/$(APP)-sections.ld

build/res.stamp: resources/$(APP).rcp src/resources.h resources/smallfont.nfnt resources/largefont.nfnt resources/emoji.bin resources/icon/*.bmp | build
	rm -rf build/res && mkdir -p build/res
	$(PILRC) -q -allowEditID -I src $< build/res
	touch $@

build/$(APP).prc: build/$(APP) build/res.stamp
	python3 tools/check_sections.py $(OBJS)
	python3 tools/check_ui.py build/res resources/largefont.nfnt $(SRCS)
	python3 tools/check_source.py resources/$(APP).rcp src/resources.h $(SRCS) src/*.h src/ui/*.h
	build-prc -v $(VERNUM) -o $@ $(APP).def build/$(APP) build/res/*.bin

rom: build/VMUpdater.prc

# The module's apps are one code segment each.
build/VMInstaller.prc: $(INSTALLER_SRCS) $(MODULE_DEPS) resources/$(APP).rcp | build
	rm -rf build/res-installer && mkdir -p build/res-installer
	$(PILRC) -q -I module module/installer.rcp build/res-installer
	$(CC) $(CFLAGS) -DVM_ONE_SEGMENT -o build/installer $(INSTALLER_SRCS)
	python3 tools/check_ui.py build/res-installer resources/largefont.nfnt $(INSTALLER_SRCS)
	build-prc -v $(VERNUM) -o $@ module/installer.def build/installer build/res-installer/*.bin

build/VMUpdater.prc: build/$(APP).prc build/VMInstaller.prc $(UPDATER_SRCS) $(WORLD_MAP)
	rm -rf build/res-updater && mkdir -p build/res-updater
	$(PILRC) -q -I module module/updater.rcp build/res-updater
	$(CC) $(CFLAGS) -DVM_ONE_SEGMENT -o build/updater $(UPDATER_SRCS)
	python3 tools/check_ui.py build/res-updater resources/largefont.nfnt $(UPDATER_SRCS)
	python3 tools/make_rom.py --version $(VERNUM) --out build/module.bin --chunks build/res-updater build/VMInstaller.prc build/$(APP).prc:VMap $(WORLD_MAP)
	build-prc -v $(VERNUM) -o $@ module/updater.def build/updater build/res-updater/*.bin

test: | build
	python3 -B tests/test_make_rom.py
	sh tests/test_build_label.sh
	gcc -std=c99 -Wall -Wextra -o build/test_romwrite tests/test_romwrite.c module/rom_write.c src/sb_flash.c
	build/test_romwrite
	gcc -std=c99 -Wall -Wextra -o build/test_install tests/test_install.c module/install_core.c
	build/test_install
	gcc -std=c99 -Wall -Wextra -o build/test_protocol tests/test_protocol.c src/protocol.c src/sha256.c src/remote_fmt.c
	build/test_protocol
	gcc -std=c99 -Wall -Wextra -o build/test_text tests/test_text.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	build/test_text
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -o build/test_field_font tests/test_field_font.c src/ui/field_font.c src/ui/fontmetrics.c
	build/test_field_font
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -o build/test_names tests/test_names.c src/name_fmt.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	build/test_names
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Wno-multichar -Itests/palm -Isrc -o build/test_store tests/test_store.c tests/palm/dm_fake.c src/store.c src/drafts.c src/passwords.c src/batt_log.c src/batt_graph.c
	ASAN_OPTIONS=detect_leaks=0 build/test_store
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Wno-multichar -Itests/palm -Isrc -o build/test_outbox tests/test_outbox.c tests/palm/dm_fake.c src/outbox.c src/messages.c src/msg_keep.c src/reactions.c src/reaction_fmt.c src/rxpath.c src/sha256.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_outbox
	gcc -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -g $(SANITIZE) -Wno-multichar -Itests/palm -Isrc -o build/test_contacts tests/test_contacts.c tests/palm/dm_fake.c src/contacts.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_contacts
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -o build/test_echo tests/test_echo.c src/echo.c src/protocol.c
	build/test_echo
	gcc -std=c99 -Wall -Wextra -o build/test_sblora tests/test_sblora.c src/sb_uart.c
	build/test_sblora
	gcc -std=c99 -Wall -Wextra -o build/test_sbflash tests/test_sbflash.c src/sb_flash.c src/sb_pins.c
	build/test_sbflash
	gcc -std=c99 -Wall -Wextra -o build/test_entropy tests/test_entropy.c src/entropy.c src/sha256.c
	build/test_entropy
	gcc -std=c99 -Wall -Wextra -o build/test_request tests/test_request.c src/request.c src/protocol.c
	build/test_request
	gcc -std=c99 -Wall -Wextra -o build/test_msg_keep tests/test_msg_keep.c src/msg_keep.c
	build/test_msg_keep
	gcc -std=c99 -Wall -Wextra -o build/test_batt tests/test_batt.c src/batt_level.c
	build/test_batt
	gcc -std=c99 -Wall -Wextra -o build/test_contact_find tests/test_contact_find.c src/contact_find.c src/text_find.c
	build/test_contact_find
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -o build/test_pos tests/test_pos.c src/pos_fmt.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_pos
	gcc -std=c99 -Wall -Wextra -o build/test_text_find tests/test_text_find.c src/text_find.c
	build/test_text_find
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Wno-multichar -Itests/palm -Isrc -o build/test_convos tests/test_convos.c src/convos.c src/fresh.c src/text_find.c src/pins.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_convos
	gcc -std=c99 -Wall -Wextra -o build/test_new_nodes tests/test_new_nodes.c src/new_nodes.c
	build/test_new_nodes
	gcc -std=c99 -Wall -Wextra -Isrc -o build/test_screens tests/test_screens.c src/screen_fmt.c src/batt_level.c src/batt_graph.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	build/test_screens
	gcc -std=c99 -Wall -Wextra -o build/test_scopes tests/test_scopes.c src/scope_proto.c src/protocol.c src/sha256.c
	build/test_scopes
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -D_DEFAULT_SOURCE -o build/test_map tests/test_map.c src/map_geo.c src/map_vec.c src/map_scale.c -lm
	ASAN_OPTIONS=detect_leaks=0 build/test_map
	gcc -std=c99 -Wall -Wextra -o build/test_reactions tests/test_reactions.c src/reaction_fmt.c src/rxpath.c src/sha256.c
	build/test_reactions
	gcc -std=c99 -Wall -Wextra -o build/test_protocol2 tests/test_protocol2.c src/protocol2.c src/protocol.c
	build/test_protocol2
	sh tests/test_changelog.sh
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Isrc -o build/test_mcoimg tests/test_mcoimg.c src/mcoimg.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_mcoimg
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Isrc -o build/test_mco4 tests/test_mco4.c src/mco4.c src/mco4_draw.c src/mco4_enc.c src/mcoimg.c src/mcotxt.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c -lm
	ASAN_OPTIONS=detect_leaks=0 build/test_mco4
	gcc -std=c99 -Wall -Wextra -g $(SANITIZE) -Isrc -o build/test_sq1 tests/test_sq1.c src/sq1.c src/sq1_roll.c src/mcoimg.c src/ui/text.c src/ui/fontmetrics.c src/protocol.c
	ASAN_OPTIONS=detect_leaks=0 build/test_sq1

build:
	mkdir -p build

# The MCOimg decoder reads untrusted radio input: test it under AddressSanitizer
# and UBSan when the compiler has them. UBSan's findings fail the test (by default
# they're only printed).
SANITIZE := $(shell echo 'int main(void){return 0;}' | gcc -fsanitize=address,undefined -fno-sanitize-recover=undefined -x c - -o /dev/null 2>/dev/null && echo -fsanitize=address,undefined -fno-sanitize-recover=undefined)

endif

install: all
	@if pgrep -f tools/visor_bridge.py >/dev/null; then \
	  echo "Stopping visor_bridge.py (it would grab the Visor during HotSync)"; \
	  pkill -f tools/visor_bridge.py; sleep 1; fi
	@echo "Press the HotSync button on the Visor cradle..."
	$(PILOT_XFER) -p $(PORT) -i build/$(APP).prc

install-rom: rom
	@if pgrep -f tools/visor_bridge.py >/dev/null; then \
	  echo "Stopping visor_bridge.py (it would grab the Visor during HotSync)"; \
	  pkill -f tools/visor_bridge.py; sleep 1; fi
	@echo "Press the HotSync button on the Visor cradle..."
	$(PILOT_XFER) -p $(PORT) -i build/VMUpdater.prc

# Screenshots taken on the Visor (Options > Screenshot) into build/shots/ as PNGs.
# Press HotSync when asked; the database stays on the Visor (converted ones are skipped).
shots: | build
	@if pgrep -f tools/visor_bridge.py >/dev/null; then \
	  echo "Stopping visor_bridge.py (it would grab the Visor during HotSync)"; \
	  pkill -f tools/visor_bridge.py; sleep 1; fi
	@echo "Press the HotSync button on the Visor cradle..."
	rm -f build/VisorMeshShots.pdb
	cd build && $(PILOT_XFER) -p $(PORT) -f VisorMeshShots
	@test -f build/VisorMeshShots.pdb || { echo "No VisorMeshShots on the Visor: take a screenshot first (Options > Screenshot)."; exit 1; }
	python3 tools/shots.py build/VisorMeshShots.pdb build/shots

# The basemap (tools/make_map.py; OSM data cached in tools/map-cache). `make map`
# downloads on the first run; MAP_ARGS passes options, e.g. MAP_ARGS="--max-zoom 12".
map: | build
	python3 tools/make_map.py --cache tools/map-cache --fetch --out build/VisorMeshMap.pdb $(MAP_ARGS)

install-map:
	@if pgrep -f tools/visor_bridge.py >/dev/null; then \
	  echo "Stopping visor_bridge.py (it would grab the Visor during HotSync)"; \
	  pkill -f tools/visor_bridge.py; sleep 1; fi
	@echo "Press the HotSync button on the Visor cradle..."
	$(PILOT_XFER) -p $(PORT) -i build/VisorMeshMap.pdb

# The basic world map (tools/make_world_map.py; Natural Earth data). Needs uv, for Shapely.
world-map:
	uv run -q --with shapely python3 -B tools/make_world_map.py --cache tools/map-cache/natural-earth $(if $(wildcard tools/map-cache/natural-earth/ne_10m_roads.geojson),,--fetch) --out $(WORLD_MAP)

# The app and the world map in one HotSync, for a Visor without the module.
install-world: all
	@if pgrep -f tools/visor_bridge.py >/dev/null; then \
	  echo "Stopping visor_bridge.py (it would grab the Visor during HotSync)"; \
	  pkill -f tools/visor_bridge.py; sleep 1; fi
	@echo "Press the HotSync button on the Visor cradle..."
	$(PILOT_XFER) -p $(PORT) -i build/$(APP).prc $(WORLD_MAP)

clean:
	rm -rf build

# Editor support: clangd can't see the SDK inside the image, so copy it out.
editor: image
	rm -rf .sdk && mkdir -p .sdk
	cid=$$(docker create --platform linux/amd64 $(DOCKER_IMAGE)) && \
	  docker cp -q $$cid:/opt/palmdev/sdk-3.5/include .sdk/sdk-3.5; docker rm $$cid >/dev/null
	printf '%s\n' -std=gnu89 -D__palmos__=1 -Isrc -Wno-implicit-int -Wno-pointer-sign \
	  -Wno-deprecated-non-prototype -Wno-incompatible-library-redeclaration \
	  -Wno-ignored-attributes -Wno-pragma-once-outside-header > compile_flags.txt
	find .sdk/sdk-3.5 -type d | sed 's|^|-I|' >> compile_flags.txt

.PHONY: all rom install-rom test image install clean editor map install-map world-map install-world shots
