# DotRDC Renderer dependency: compile only the upstream CPU foundation into
# application-local objects, with the same SH4ZAM headers as the renderer.
SH4DER_ROOT ?= $(KOS_BASE)/addons/libsh4der/upstream
SH4DER_NAMES := sh4der_core sh4der_blade sh4der_holo sh4der_bloom sh4dow_dc sh4dow_foot
SH4DER_OBJECTS = $(addprefix $(OUT)/effects/,$(addsuffix .o,$(SH4DER_NAMES)))

OUT ?= ../work/native-starter
.DEFAULT_GOAL := all
DECOMP ?= ../work/dotr-decomp
AUDIO ?= 0
OVERLAYS ?= 1
# Keep the resident image, including the SDK's AICA firmware and BSS, below these slots.
OVERLAY_BASE ?= 0x8c380000
OVL := $(OUT)/overlays
ifneq ($(filter $(OVERLAYS),0 1),$(OVERLAYS))
$(error OVERLAYS must be 0 or 1)
endif
# Experimental clamped ambient/diffuse path; retail VU1 lighting parity is open.
LIGHTING ?= 0
# Optional SH4DOW model self-shadows.
EFFECTS ?= 0
MAP_BLUE_WATER ?= 1
ifneq ($(filter $(EFFECTS),0 1),$(EFFECTS))
$(error EFFECTS must be 0 or 1)
endif
CACHE_MODE ?= 0
PRACTICE_SMOKE ?= 0
ifneq ($(filter $(PRACTICE_SMOKE),0 1 2 3 4 5),$(PRACTICE_SMOKE))
$(error PRACTICE_SMOKE must be 0 (normal), 1 (campaign practice), or a standalone lesson 2..5)
endif
ifneq ($(filter $(CACHE_MODE),0 1 2 3),$(CACHE_MODE))
$(error CACHE_MODE must be 0 (normal), 1 (ORA), 2 (ORA+OIX), or 3 (OIX))
endif
ifneq ($(filter $(LIGHTING),0 1),$(LIGHTING))
$(error LIGHTING must be 0 or 1)
endif
MKDCDISC ?= mkdcdisc
ENDING_PYTHON ?= python3
ENDING_FFMPEG ?= ffmpeg
ENDING_LZ4 ?= liblz4.dylib
DISC ?=
TEXEVE ?=
TEXETC ?=
SLUS ?= $(DECOMP)/assets/SLUS_205.15
empty :=
space := $(empty) $(empty)
TEXEVE_DEP := $(subst $(space),\ ,$(TEXEVE))
TEXETC_DEP := $(subst $(space),\ ,$(TEXETC))
ifneq ($(filter $(AUDIO),0 1),$(AUDIO))
$(error AUDIO must be 0 or 1)
endif
GEN := $(OUT)/generated
INCLUDES := -Iinclude -I$(GEN) -I../dreamcast/include
INCLUDES += -I$(dir $(SH4DER_ROOT))../include -I$(SH4DER_ROOT)/include -I$(SH4DER_ROOT)/sh4dow-dc/include
WARN := -Wall -Wextra -Werror
HOST_PLATFORM ?= tests/host_platform.c
SH4ZAM_SDK ?= $(KOS_BASE)
SH4ZAM_SDK := $(abspath $(SH4ZAM_SDK))
SH4ZAM_REVISION ?= $(shell git -C "$(SH4ZAM_SDK)" rev-parse --verify HEAD:addons/libsh4zam/upstream)
override SH4ZAM_HEADERS := $(SH4ZAM_SDK)/addons/libsh4zam/upstream/include
override SH4ZAM_LIBRARY := $(SH4ZAM_SDK)/addons/lib/dreamcast/libsh4zam.a
export SH4ZAM_SDK SH4ZAM_HEADERS
SH4ZAM_CONFIG ?= $(OUT)/sh4zam-config.json
# The resident, overlays and local shader objects use the SDK's pinned math.
export KOS_CFLAGS := -I$(SH4ZAM_HEADERS) $(KOS_CFLAGS)
# kos-cc appends the SDK's default libraries after the explicit link inputs.
# Keep its second archive position (kernel references may need it), but resolve
# that position to the same SH4ZAM archive rather than the kernel SDK's old one.
export KOS_LIBS := $(patsubst -lsh4zam,$(SH4ZAM_LIBRARY),$(KOS_LIBS))
COMMON := -std=gnu17 -O2 -fno-strict-aliasing $(WARN) $(INCLUDES)
SOURCES := src/campaign_map.c tests/map_test.c $(GEN)/recovered.c src/resident.c tests/resident_test.c $(GEN)/recovered_data.c $(GEN)/recovered_card_ids.c $(GEN)/data_tables.c src/profile.c tests/profile_test.c src/opening.c tests/opening_test.c src/campaign_scene.c src/c400.c tests/campaign_test.c src/c401.c src/dialogue.c tests/dialogue_test.c
SOURCES += src/campaign_flow.c tests/flow_test.c src/practice.c tests/practice_test.c
SOURCES += src/duel_rules.c $(GEN)/recovered_rules.c
SOURCES += src/duel_core.c src/tutorial.c tests/duel_test.c $(GEN)/recovered_duel.c $(GEN)/recovered_tutorial.c
SOURCES += src/duel_ui.c src/pad.c src/campaign_save.c src/campaign_deck.c src/custom_duel.c
OBJECTS := $(OUT)/campaign_map.o $(OUT)/map_test.o $(OUT)/recovered.o $(OUT)/resident.o $(OUT)/resident_test.o $(OUT)/main.o $(OUT)/renderer.o
OBJECTS += $(OUT)/c401.o $(OUT)/dialogue.o $(OUT)/dialogue_test.o
OBJECTS += $(OUT)/campaign_flow.o $(OUT)/flow_test.o $(OUT)/practice.o $(OUT)/practice_test.o
OBJECTS += $(OUT)/duel_rules.o $(OUT)/recovered_rules.o
OBJECTS += $(OUT)/duel_core.o $(OUT)/tutorial.o $(OUT)/duel_test.o $(OUT)/recovered_duel.o $(OUT)/recovered_tutorial.o
OBJECTS += $(OUT)/duel_ui.o $(OUT)/pad.o $(OUT)/campaign_save.o $(OUT)/campaign_deck.o $(OUT)/custom_duel.o
$(OUT)/custom_duel.o: src/custom_duel.c include/custom_duel.h include/campaign_deck.h include/campaign_save.h include/practice.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/resident.o $(OUT)/renderer.o $(OUT)/practice.o: include/custom_duel.h
$(OUT)/main.o $(OUT)/resident_test.o: include/custom_duel.h
$(OUT)/opening.o $(OUT)/tutorial.o $(OUT)/resident.o $(OUT)/resident_test.o $(OUT)/renderer.o: include/campaign_deck.h
$(OUT)/campaign_save.o: src/campaign_save.c include/campaign_save.h include/campaign_map.h include/campaign_deck.h include/opening.h include/dialogue.h include/profile.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/campaign_deck.o: src/campaign_deck.c include/campaign_deck.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
OBJECTS += $(OUT)/campaign_scene.o $(OUT)/c400.o $(OUT)/campaign_test.o
OBJECTS += $(OUT)/opening.o $(OUT)/opening_test.o
OBJECTS += $(OUT)/recovered_data.o $(OUT)/recovered_card_ids.o $(OUT)/data_tables.o $(OUT)/profile.o $(OUT)/profile_test.o
ifeq ($(OVERLAYS),1)
OBJECTS := $(filter-out $(OUT)/c400.o $(OUT)/c401.o,$(OBJECTS))
OBJECTS += $(OUT)/effect_overlay.o $(OVL)/catalog.o $(OVL)/loader-overlay.o $(OVL)/loader-package.o $(OVL)/loader-sha256.o
OVERLAY_OBJECTS := $(OVL)/catalog.o $(OVL)/loader-overlay.o $(OVL)/loader-package.o $(OVL)/loader-sha256.o
$(OUT)/overlay-config: FORCE
	@mkdir -p $(OUT)
	@printf '%s\n' '$(OVERLAY_BASE)' > $@.tmp
	@cmp -s $@ $@.tmp && rm $@.tmp || mv $@.tmp $@
$(OVL)/prepared: tools/build_effects.py src/effect_module.c src/c400.c src/c401.c include/effect_module.h include/dotrdc_math.h include/campaign_scene.h $(GEN)/recovered_types.h $(OUT)/overlay-config
	python3 -B tools/build_effects.py "$(OUT)" --base "$(OVERLAY_BASE)"
$(OVERLAY_OBJECTS): $(OVL)/prepared
	@test -f $@
$(OUT)/effect_overlay.o: src/effect_overlay.c include/effect_overlay.h include/effect_module.h $(OVL)/prepared
	kos-cc $(COMMON) -I$(OVL)/packages -c $< -o $@
endif
ifeq ($(AUDIO),1)
OBJECTS += $(OUT)/audio.o
endif
# Recompile every consumer and overlay when the selected math headers/library
# change, including when switching back from an isolated dependency candidate.
ifneq ($(strip $(SH4ZAM_CONFIG)),)
$(OBJECTS): $(SH4ZAM_CONFIG)
ifeq ($(OVERLAYS),1)
$(OVL)/prepared: $(SH4ZAM_CONFIG)
endif
endif
.PHONY: all host-test math-test asset-test disc FORCE
all: math-test $(OUT)/dotrdc.elf $(OUT)/dotrdc.bin

host-test: math-test
math-test:
	python3 -B tests/math_policy_test.py

FORCE:

$(SH4ZAM_CONFIG): FORCE tools/check_sh4zam.py
	python3 -B tools/check_sh4zam.py "$(SH4ZAM_SDK)" "$(SH4ZAM_REVISION)" "$@"

# Validate the pinned inputs on every invocation; unchanged outputs retain mtimes.
$(GEN)/recovered.c: FORCE tools/extract_resident.py $(DECOMP)/src/core/main.c $(DECOMP)/src/game/szgame.c $(DECOMP)/src/game/szfade.c $(DECOMP)/include/structs.h
	python3 -B tools/extract_resident.py $(DECOMP) $(GEN)
$(GEN)/recovered_types.h $(GEN)/provenance.json: $(GEN)/recovered.c
	@test -f $@

$(OUT)/audio-config.h: FORCE
	@mkdir -p $(OUT)
	@printf '#define DOTR_LEGACY_AUDIO %s\n#define DOTR_EFFECT_OVERLAYS %s\n' '$(AUDIO)' '$(OVERLAYS)' > $@.tmp
	@cmp -s $@ $@.tmp && rm $@.tmp || mv $@.tmp $@

$(OUT)/recovered.o: $(GEN)/recovered.c include/resident.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/resident.o: src/resident.c include/resident.h $(GEN)/recovered.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/resident_test.o: tests/resident_test.c include/resident.h $(GEN)/recovered.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/main.o: include/frame_pacer.h
$(OUT)/main.o: src/main.c include/maple_controls.h include/resident.h include/render_cache.h $(GEN)/recovered.c $(OUT)/audio-config.h $(OUT)/renderer-config.h
	kos-cc $(COMMON) -include $(OUT)/audio-config.h -include $(OUT)/renderer-config.h -c $< -o $@
$(OUT)/renderer-config.h: FORCE
	@mkdir -p $(OUT)
	@printf '#define DOTR_PREPARED_LIGHTING %s\n#define DOTR_RENDER_CACHE_MODE %s\n#define DOTR_PRACTICE_SMOKE %s\n#define DOTR_RENDER_EFFECTS %s\n#define DOTR_MAP_BLUE_WATER %s\n' '$(LIGHTING)' '$(CACHE_MODE)' '$(PRACTICE_SMOKE)' '$(EFFECTS)' '$(MAP_BLUE_WATER)' > $@.tmp
	@cmp -s $@ $@.tmp && rm $@.tmp || mv $@.tmp $@
$(OUT)/renderer.o: src/renderer.c $(wildcard src/renderer/*.inc) src/renderer/render_passes.inc include/resident.h include/render_cache.h $(GEN)/recovered.c $(OUT)/renderer-config.h
	kos-cc $(COMMON) -include $(OUT)/renderer-config.h -c $< -o $@
$(OUT)/title_audio.o: ../dreamcast/src/title_audio.c $(GEN)/recovered.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/title_sfx.o: ../dreamcast/src/title_sfx.c $(GEN)/recovered.c
	kos-cc $(COMMON) -c $< -o $@
OBJECTS += $(OUT)/renderer-effects.o
$(OUT)/dotrdc.elf: $(OBJECTS) $(OUT)/libdotrdc-sh4der.a $(SH4ZAM_LIBRARY) $(KOS_BASE)/lib/$(KOS_ARCH)/libkallisti.a Makefile tools/check_sh4zam.py
ifeq ($(OVERLAYS),1)
	KOS_LDFLAGS="$(filter-out -T$(KOS_BASE)/utils/ldscripts/shlelf.xc,$(KOS_LDFLAGS))" kos-cc -T$(OVL)/resident.ld -Wl,-Map,$(OUT)/dotrdc.map -o $@ $(OBJECTS) $(OUT)/libdotrdc-sh4der.a $(SH4ZAM_LIBRARY) -llz4 -lm
	python3 -B $(KOS_BASE)/utils/kos-overlay/project.py check-resident $(OVL)/overlays.json $@ --ram-end 0x8d000000 --stack-bytes 65536 > $(OVL)/resident-check.json
else
	kos-cc -Wl,-Map,$(OUT)/dotrdc.map -o $@ $(OBJECTS) $(OUT)/libdotrdc-sh4der.a $(SH4ZAM_LIBRARY) -llz4 -lm
endif
	python3 -B tools/check_sh4zam.py "$(SH4ZAM_SDK)" "$(SH4ZAM_REVISION)" "$(SH4ZAM_CONFIG)" "$(OUT)/dotrdc.map"
$(OUT)/dotrdc.bin: $(OUT)/dotrdc.elf
	$(KOS_OBJCOPY) -O binary $< $@
$(OBJECTS): $(GEN)/recovered_types.h
$(OBJECTS): include/dotrdc_math.h include/practice_camera.h include/practice_view.h
$(OBJECTS): $(GEN)/profile_api.h include/profile.h
$(GEN)/recovered_data.c: FORCE tools/extract_data.py tools/extract_resident.py $(DECOMP)/src/system/szdata.c $(DECOMP)/src/duel/szduel_state.c $(DECOMP)/include/functions.h $(SLUS)
	python3 -B tools/extract_data.py "$(DECOMP)" "$(SLUS)" "$(GEN)"
$(GEN)/profile_api.h $(GEN)/recovered_card_ids.c $(GEN)/data_tables.c: $(GEN)/recovered_data.c
	@test -f $@
$(OUT)/recovered_data.o: $(GEN)/recovered_data.c
	kos-cc $(COMMON) -Wno-sign-compare -c $< -o $@
$(OUT)/recovered_card_ids.o: $(GEN)/recovered_card_ids.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/data_tables.o: $(GEN)/data_tables.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/profile.o: src/profile.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/profile_test.o: tests/profile_test.c
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/main.o $(OUT)/renderer.o: include/dotrdc_renderer.h
$(OUT)/renderer.o: $(GEN)/title_assets.h
$(OUT)/main.o $(OUT)/title_audio.o: ../dreamcast/include/dotr/title_audio.h
$(OUT)/main.o $(OUT)/title_sfx.o: ../dreamcast/include/dotr/title_sfx.h
host-test: $(SH4ZAM_CONFIG) $(GEN)/dialogue_logic.inc $(GEN)/dialogue_data.h $(GEN)/opening_logic.inc $(GEN)/recovered.c $(GEN)/recovered_types.h $(GEN)/profile_api.h $(GEN)/data_tables.c $(GEN)/recovered_card_ids.c
	cc $(COMMON) -isystem $(SH4ZAM_HEADERS) -DDOTR_ROUTE_REFERENCE=1 -ffp-contract=off -Wno-sign-compare -Wno-single-bit-bitfield-constant-conversion -g -fsanitize=address,undefined $(SOURCES) $(HOST_PLATFORM) -lm -o $(OUT)/resident-host-test
	ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 $(OUT)/resident-host-test

$(GEN)/title_assets.h: tools/build_pvr_assets.py ../tools/dotr_rh2.py $(TEXETC_DEP)
	@test -n "$(TEXETC)" || { echo 'Set TEXETC to the extracted DATA/TEXETC.MRG'; exit 1; }
	python3 -B tools/build_pvr_assets.py "$(TEXETC)" "$(OUT)"

asset-test: $(GEN)/dialogue_assets.h $(GEN)/title_assets.h $(GEN)/opening_assets.h $(GEN)/campaign_assets.h
	python3 -B tests/map_assets_test.py "$(OUT)" "$(DISC)" "$(DECOMP)"
	python3 -B tests/pvr_assets_test.py "$(OUT)"
	python3 -B tests/opening_assets_test.py "$(OUT)" "$(TEXEVE)"
	python3 -B tests/campaign_assets_test.py "$(OUT)" "$(DISC)"
	python3 -B tests/dialogue_assets_test.py "$(OUT)" "$(DISC)" "$(DECOMP)"

# Local disc assets only. Optional legacy audio requires separately staged files.
.PHONY: ending-assets
ending-assets: $(OUT)/disc/ASSETS/LANCEND.VID $(OUT)/disc/audio/0090.pcm
$(OUT)/disc/ASSETS/LANCEND.VID $(OUT)/disc/audio/0090.pcm &: tools/build_lancaster_ending.py $(DISC)/MOVIE/EDMV_A5.PSS
	"$(ENDING_PYTHON)" -B tools/build_lancaster_ending.py "$(DISC)/MOVIE/EDMV_A5.PSS" "$(OUT)" --ffmpeg "$(ENDING_FFMPEG)" --lz4 "$(ENDING_LZ4)"
disc: all ending-assets
	@test -n "$(TEXETC)" || { echo 'Set TEXETC to the extracted DATA/TEXETC.MRG'; exit 1; }
	python3 -B tools/build_pvr_assets.py "$(TEXETC)" "$(OUT)"
	python3 -B tests/map_assets_test.py "$(OUT)" "$(DISC)" "$(DECOMP)"
	python3 -B tests/pvr_assets_test.py "$(OUT)"
	python3 -B tests/opening_assets_test.py "$(OUT)" "$(TEXEVE)"
	python3 -B tests/campaign_assets_test.py "$(OUT)" "$(DISC)"
	python3 -B tests/dialogue_assets_test.py "$(OUT)" "$(DISC)" "$(DECOMP)"
	"$(MKDCDISC)" -e "$(OUT)/dotrdc.elf" -D "$(OUT)/disc" -o "$(OUT)/DotRDC-resident.cdi" -n 'DotRDC resident' -N

$(GEN)/opening_assets.h: FORCE tools/build_opening.py tools/build_pvr_assets.py $(SLUS) $(TEXEVE_DEP)
	@test -n "$(TEXEVE)" || { echo 'Set TEXEVE to extracted DATA/TEXEVE.MRG'; exit 1; }
	python3 -B tools/build_opening.py "$(DECOMP)" "$(SLUS)" "$(TEXEVE)" "$(OUT)"
$(GEN)/opening_logic.inc: $(GEN)/opening_assets.h
	@test -f $@
$(OUT)/opening.o: src/opening.c include/opening.h $(GEN)/opening_logic.inc
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/opening_test.o: tests/opening_test.c include/opening.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/renderer.o: $(GEN)/opening_assets.h include/opening.h
$(OUT)/resident.o $(OUT)/resident_test.o: include/opening.h

$(GEN)/campaign_assets.h: FORCE tools/build_campaign.py tools/inspect_campaign.py tools/build_pvr_assets.py ../tools/dotr_rh2.py
	@test -n "$(DISC)" || { echo 'Set DISC to the extracted disc directory'; exit 1; }
	python3 -B tools/build_campaign.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(OUT)/campaign_scene.o: src/campaign_scene.c include/campaign_scene.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/c400.o: src/c400.c include/campaign_scene.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/campaign_test.o: tests/campaign_test.c include/campaign_scene.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/renderer.o: $(GEN)/campaign_assets.h include/campaign_scene.h include/stone_projection.h src/renderer/campaign_video.inc
$(OUT)/opening.o: include/campaign_scene.h
$(OUT)/opening.o $(OUT)/campaign_map.o $(OUT)/map_test.o $(OUT)/resident.o $(OUT)/resident_test.o $(OUT)/practice.o $(OUT)/practice_test.o: include/dialogue.h

$(GEN)/dialogue_assets.h: FORCE tools/build_dialogue.py tools/maple_controls.py tools/build_opening.py $(SLUS)
	python3 -B tools/build_dialogue.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(GEN)/dialogue_data.h $(GEN)/dialogue_logic.inc: $(GEN)/dialogue_assets.h
	@test -f $@
$(OUT)/c401.o: src/c401.c include/campaign_scene.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/dialogue.o: src/dialogue.c include/dialogue.h $(GEN)/dialogue_data.h $(GEN)/dialogue_logic.inc
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/dialogue_test.o: tests/dialogue_test.c include/dialogue.h $(GEN)/dialogue_data.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/renderer.o: src/renderer/dialogue_video.inc include/dialogue.h $(GEN)/dialogue_assets.h
$(OUT)/opening.o $(OUT)/resident.o $(OUT)/resident_test.o: include/dialogue.h

$(GEN)/map_assets.h: FORCE tools/build_map.py tools/inspect_campaign.py tools/build_opening.py
	python3 -B tools/build_map.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(GEN)/map_data.h: $(GEN)/map_assets.h
	@test -f $@
$(OUT)/campaign_map.o: src/campaign_map.c include/campaign_map.h include/dotr_pad.h include/dotrdc_math.h include/profile.h $(GEN)/profile_api.h $(GEN)/map_data.h $(GEN)/recovered_types.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/campaign_map.o $(OUT)/map_test.o $(OUT)/recovered_data.o: include/campaign_deck.h
$(GEN)/campaign_deck_assets.h: tools/build_campaign_deck.py tools/build_pvr_assets.py tools/maple_controls.py $(SLUS)
	python3 -B tools/build_campaign_deck.py "$(SLUS)" "$(DISC)" "$(OUT)"
$(OUT)/renderer.o: include/campaign_deck.h $(GEN)/campaign_deck_assets.h
$(OUT)/recovered_data.o: $(GEN)/duel_api.h
asset-test: $(GEN)/campaign_deck_assets.h
$(OUT)/map_test.o: tests/map_test.c include/campaign_map.h include/practice.h include/tutorial.h $(GEN)/profile_api.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
host-test: $(GEN)/map_data.h
$(OUT)/renderer.o: $(GEN)/map_assets.h $(GEN)/map_data.h include/campaign_map.h src/renderer/map_video.inc
$(OUT)/resident.o $(OUT)/campaign_scene.o $(OUT)/dialogue.o $(OUT)/main.o: include/campaign_map.h
$(OUT)/campaign_map.o $(OUT)/map_test.o $(OUT)/resident.o $(OUT)/main.o $(OUT)/renderer.o: include/campaign_flow.h
$(OUT)/resident_test.o: include/campaign_map.h include/campaign_flow.h
asset-test: $(GEN)/map_assets.h

$(GEN)/route_data.h: FORCE tools/build_routes.py $(SLUS) $(DECOMP)/src/campaign/taku_ui.c
	python3 -B tools/build_routes.py "$(DECOMP)" "$(OUT)"
$(GEN)/route_reference.inc: $(GEN)/route_data.h
	@test -f $@
$(OUT)/campaign_flow.o: src/campaign_flow.c include/campaign_flow.h $(GEN)/route_data.h $(GEN)/map_data.h
	kos-cc $(COMMON) -ffp-contract=off -c $< -o $@
$(OUT)/flow_test.o: tests/flow_test.c include/campaign_flow.h $(GEN)/route_data.h
	kos-cc $(COMMON) -ffp-contract=off -c $< -o $@
$(OUT)/main.o: include/campaign_flow.h
host-test: $(GEN)/route_data.h $(GEN)/route_reference.inc

$(GEN)/practice_assets.h: tools/build_practice.py tools/practice_material.py tools/practice_normals.py tools/pack_practice_textures.py tools/pvr_vq_palette.py tools/pack_compact_practice.py tools/install_practice_vq_trial.py tools/encode_practice_vq.c tools/restrip_practice.py tools/practice_motion.py tools/bake_practice_lighting.c $(KOS_LIGHTING) $(SLUS)
	python3 -B tools/build_practice.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(GEN)/practice_data.h: $(GEN)/practice_assets.h
	@test -f $@
$(OUT)/practice.o: src/practice.c include/practice.h include/tutorial.h include/duel_core.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/practice_test.o: tests/practice_test.c include/practice.h $(GEN)/practice_data.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/renderer.o: src/renderer/practice_video.inc src/renderer/practice_picture.inc $(GEN)/practice_assets.h include/practice.h include/practice_view.h include/practice_batch.h
host-test: $(GEN)/practice_data.h

.PHONY: practice-render-test
practice-render-test: $(GEN)/practice_assets.h
	python3 -B tests/run_practice_render.py "$(KOS_BASE)" "$(OUT)"

.PHONY: practice-lighting-test practice-board-test
practice-lighting-test: $(GEN)/practice_assets.h
	python3 -B tests/practice_lighting_test.py "$(OUT)"
practice-board-test: $(GEN)/practice_assets.h
	python3 -B tests/run_practice_board.py "$(KOS_BASE)" "$(OUT)"

.PHONY: practice-motion-test
practice-motion-test: $(GEN)/practice_assets.h $(GEN)/practice_motion_assets.h
	python3 -B tests/practice_motion_decode_test.py
	python3 -B tests/run_practice_motion.py "$(KOS_BASE)" "$(OUT)"

.PHONY: practice-normal-test
practice-normal-test: $(GEN)/practice_assets.h $(GEN)/practice_motion_assets.h
	python3 -B tests/run_practice_normals.py "$(KOS_BASE)" "$(OUT)"
	python3 -B tests/run_practice_motion.py "$(KOS_BASE)" "$(OUT)" --lit

.PHONY: practice-asset-test
practice-asset-test: $(GEN)/practice_assets.h
	python3 -B tests/practice_assets_test.py "$(OUT)" "$(DISC)"

$(GEN)/recovered_duel.c: FORCE tools/extract_duel.py tools/extract_resident.py
	python3 -B tools/extract_duel.py "$(DECOMP)" "$(GEN)"
$(GEN)/duel_api.h $(GEN)/recovered_tutorial.c $(GEN)/recovered_rules.c: $(GEN)/recovered_duel.c
	@test -f $@
$(OUT)/recovered_duel.o: $(GEN)/recovered_duel.c include/duel_core.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/recovered_tutorial.o: $(GEN)/recovered_tutorial.c include/tutorial.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/duel_core.o: src/duel_core.c include/duel_core.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/tutorial.o: src/tutorial.c include/tutorial.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/tutorial.o: src/tutorial_rules.inc src/tutorial_join.inc src/tutorial_reactions.inc src/campaign_ai.inc include/abbreviated_player.h include/abbreviated_sequence.h include/abbreviated_battle.h
$(OUT)/tutorial.o $(OUT)/renderer.o: include/fusion_motion.h
$(OUT)/tutorial.o $(OUT)/renderer.o $(OUT)/practice.o $(OUT)/main.o $(OUT)/duel_test.o $(OUT)/practice_test.o $(OUT)/recovered_tutorial.o $(OUT)/duel_ui.o $(OUT)/resident_test.o: include/tutorial.h include/reaction_motion.h
$(OUT)/duel_test.o: tests/duel_test.c include/tutorial.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/practice.o $(OUT)/practice_test.o $(OUT)/main.o $(OUT)/renderer.o: include/tutorial.h include/duel_core.h $(GEN)/duel_api.h
$(GEN)/tutorial_assets.h: FORCE tools/build_tutorial.py tools/pvr_vq_palette.py tools/maple_controls.py tools/pvr_indexed.py $(GEN)/recovered_tutorial.c $(SLUS)
	python3 -B tools/build_tutorial.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(OUT)/renderer.o: $(GEN)/tutorial_assets.h
$(OUT)/renderer.o: include/practice_motion.h $(GEN)/practice_motion_assets.h
$(OUT)/renderer.o: include/practice_lighting.h src/renderer/practice_light_workspace.inc
$(GEN)/practice_motion_assets.h: $(GEN)/practice_assets.h
	@test -f $@
host-test: $(GEN)/recovered_duel.c $(GEN)/recovered_tutorial.c $(GEN)/duel_api.h
.PHONY: tutorial-asset-test
tutorial-asset-test: $(GEN)/tutorial_assets.h
	python3 -B tests/tutorial_assets_test.py "$(OUT)" "$(DISC)" "$(DECOMP)"
asset-test disc: tutorial-asset-test
$(GEN)/duel_ui_assets.h: tools/build_duel_ui.py tools/pvr_indexed.py tools/pvr_vq_palette.py $(SLUS) $(GEN)/recovered_duel.c
	python3 -B tools/build_duel_ui.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(OUT)/duel_ui.o: src/duel_ui.c include/practice.h include/duel_ui.h include/tutorial.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/renderer.o: src/renderer/duel_video.inc include/duel_ui.h $(GEN)/duel_ui_assets.h
$(GEN)/abbreviated_assets.h: tools/prepare_abbreviated_battle.py $(SLUS)
	@mkdir -p "$(OUT)/prepared-battle"
	python3 -B tools/prepare_abbreviated_battle.py "$(DECOMP)" "$(DISC)" "$(OUT)/prepared-battle" --install "$(OUT)"
$(GEN)/abbreviated_catalog.h: $(GEN)/abbreviated_assets.h
	@test -f $@
$(OUT)/renderer.o: $(GEN)/abbreviated_assets.h $(GEN)/abbreviated_catalog.h include/abbreviated_player.h include/abbreviated_card_matrix.h
$(OUT)/practice.o $(OUT)/duel_test.o: include/duel_ui.h
$(OUT)/practice_test.o: include/maple_controls.h
$(OUT)/practice_test.o: include/campaign_map.h
$(OUT)/campaign_map.o $(OUT)/dialogue.o $(OUT)/duel_core.o $(OUT)/main.o $(OUT)/resident.o $(OUT)/resident_test.o $(OUT)/tutorial.o: include/practice.h
.PHONY: duel-ui-asset-test
duel-ui-asset-test: $(GEN)/duel_ui_assets.h
	python3 -B tests/duel_ui_assets_test.py "$(OUT)" "$(DISC)"
asset-test disc: duel-ui-asset-test

$(OUT)/duel_rules.o: src/duel_rules.c include/duel_rules.h $(GEN)/duel_api.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/recovered_rules.o: $(GEN)/recovered_rules.c include/duel_rules.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/tutorial.o: src/tutorial_rules.inc include/duel_rules.h
host-test: $(GEN)/recovered_rules.c

$(OUT)/audio.o: src/audio.c include/audio.h $(GEN)/audio_assets.h
	kos-cc $(COMMON) -c $< -o $@

$(GEN)/effect_cues.h: tools/effect_cues.py $(wildcard $(DISC)/SOUND/CARD/SECTL.MRG)
	python3 -B tools/effect_cues.py "$(DISC)/SOUND/CARD/SECTL.MRG" "$@"
$(OUT)/tutorial.o host-test: $(GEN)/effect_cues.h

$(OUT)/renderer.o: src/renderer/spell_video.inc

$(OUT)/tutorial.o $(OUT)/renderer.o: $(GEN)/practice_catalog.h
$(GEN)/practice_catalog.h: $(GEN)/practice_assets.h
	@test -f $@

$(OUT)/renderer.o: src/renderer/texture_io.inc
host-test: $(GEN)/practice_catalog.h

.PHONY: texture-io-test
texture-io-test:
	@mkdir -p $(OUT)
	cc -std=gnu17 -O1 $(WARN) -g -fsanitize=address,undefined -pthread -Itests/texture_io_shim tests/texture_io_test.c -o $(OUT)/texture-io-test
	$(OUT)/texture-io-test
host-test: texture-io-test

$(OUT)/renderer.o: include/practice_clip.h
$(OUT)/renderer.o: include/practice_batch.h

.PHONY: practice-picture-test
practice-picture-test: $(GEN)/tutorial_assets.h $(GEN)/duel_api.h
	python3 -B tests/run_practice_picture.py "$(KOS_BASE)" "$(OUT)"
host-test: practice-picture-test

.PHONY: practice-feedback-test
practice-feedback-test:
	cc -std=gnu17 -O1 -g -fsanitize=address,undefined -I$(KOS_BASE)/utils/pvr-chunk-render-test/include -I$(KOS_BASE)/kernel/arch/dreamcast/include -Iinclude tests/practice_feedback_test.c -lm -o $(OUT)/practice-feedback-test
	$(OUT)/practice-feedback-test
host-test: practice-feedback-test

$(OUT)/tutorial.o $(OUT)/renderer.o $(OUT)/duel_test.o $(OUT)/practice.o $(OUT)/practice_test.o $(OUT)/main.o $(OUT)/duel_ui.o: include/practice_camera.h
$(OUT)/tutorial.o: $(GEN)/practice_assets.h

$(OUT)/renderer.o: src/renderer/practice_field_cards.inc src/renderer/practice_field_effects.inc include/practice_field.h $(GEN)/field_card_assets.h
$(OUT)/renderer.o: src/renderer/practice_shadows.inc include/practice_shadow.h $(GEN)/practice_shadow_assets.h
$(OUT)/renderer.o: src/renderer/practice_feedback.inc include/practice_feedback.h
$(GEN)/practice_shadow_assets.h:
	@test -f $@ || { echo 'Prepare shadows with tools/prepare_practice_shadows.py OUT using the asset Python environment'; exit 1; }
$(GEN)/field_card_assets.h:
	@test -f $@ || { echo 'Prepare field cards with tools/prepare_field_cards.py OUT using the asset Python environment'; exit 1; }


$(OUT)/effects/%.o: $(SH4DER_ROOT)/src/%.c $(wildcard $(SH4DER_ROOT)/include/*.h)
	@mkdir -p $(@D)
	kos-cc $(COMMON) -DSHZ_TLS_MODEL=SHZ_TLS_IMPLICIT -MMD -MP -c $< -o $@
$(OUT)/effects/%.o: $(SH4DER_ROOT)/sh4dow-dc/src/%.c $(SH4DER_ROOT)/sh4dow-dc/include/sh4dow_dc.h
	@mkdir -p $(@D)
	kos-cc $(COMMON) -DSHZ_TLS_MODEL=SHZ_TLS_IMPLICIT -MMD -MP -c $< -o $@
$(OUT)/renderer-effects.o: src/renderer/effects.c include/renderer_effects.h include/renderer_color.h include/practice_motion.h
	kos-cc $(COMMON) -MMD -MP -c $< -o $@
$(OUT)/renderer.o: include/renderer_effects.h include/renderer_color.h $(wildcard src/renderer/*.inc)
$(SH4DER_OBJECTS) $(OUT)/renderer-effects.o: $(SH4ZAM_CONFIG)
-include $(SH4DER_OBJECTS:.o=.d) $(OUT)/renderer-effects.d

$(OUT)/libdotrdc-sh4der.a: $(SH4DER_OBJECTS)
	kos-ar rcs $@ $^

# Loading presentation is resident across scene swaps; assets are prepared offline.
$(GEN)/loading_assets.h: tools/build_loading.py tools/build_pvr_assets.py tools/extract_resident.py ../tools/dotr_rh2.py $(DECOMP)/src/game/szgame.c
	@test -n "$(DISC)" || { echo 'Set DISC to the extracted game directory'; exit 1; }
	python3 -B tools/build_loading.py "$(DECOMP)" "$(DISC)" "$(OUT)"
$(OUT)/renderer.o: $(GEN)/loading_assets.h include/loading_screen.h include/dotrdc_prefetch.h
$(OUT)/resident.o $(OUT)/resident_test.o: include/loading_screen.h
.PHONY: loading-test
loading-test:
	@mkdir -p $(OUT)
	cc -std=gnu17 $(WARN) -g -fsanitize=address,undefined -Iinclude tests/loading_test.c -o $(OUT)/loading-test
	$(OUT)/loading-test
	cc -std=gnu17 $(WARN) -g -fsanitize=address,undefined -Iinclude tests/loading_presenter_test.c -o $(OUT)/loading-presenter-test
	$(OUT)/loading-presenter-test
host-test: loading-test

.PHONY: loading-asset-test
loading-asset-test: $(GEN)/loading_assets.h
	python3 -B tests/loading_assets_test.py "$(OUT)" "$(DISC)"
asset-test: loading-asset-test

$(OUT)/renderer.o: src/renderer/hand_card_video.inc include/card_control.h

$(OUT)/renderer.o: $(GEN)/starter_card_assets.h
$(GEN)/starter_card_assets.h:
	@test -f $@ || { echo "Prepare starter cards with tools/prepare_field_cards.py OUT --starter"; exit 1; }

$(OUT)/renderer.o $(OUT)/tutorial.o: include/practice_placement.h $(GEN)/practice_placement_assets.h
$(GEN)/practice_placement_assets.h: tools/prepare_model_placement.py $(OUT)/practice-provenance.json
	python3 tools/prepare_model_placement.py "$(DECOMP)" "$(DISC)" "$(OUT)"

$(OUT)/tutorial.o $(OUT)/duel_ui.o $(OUT)/renderer.o $(OUT)/duel_test.o $(OUT)/practice.o $(OUT)/practice_test.o: include/duel_hud.h

$(OUT)/tutorial.o $(OUT)/duel_ui.o $(OUT)/renderer.o $(OUT)/duel_test.o $(OUT)/practice.o $(OUT)/practice_test.o: include/hand_arrival.h

$(OUT)/renderer.o: include/title_presentation.h $(GEN)/title_ornaments.h
$(GEN)/title_ornaments.h: tools/build_title_ornaments.py tools/practice_motion.py $(SLUS)
	python3 -B tools/build_title_ornaments.py "$(DECOMP)" "$(DISC)" "$(OUT)"

$(OUT)/pad.o: src/pad.c include/dotr_pad.h include/resident.h $(GEN)/recovered_types.h
	kos-cc $(COMMON) -c $< -o $@
$(OUT)/resident.o $(OUT)/main.o: include/dotr_pad.h

.PHONY: pad-test
pad-test: $(GEN)/recovered_types.h
	cc -std=gnu17 $(WARN) -g -fsanitize=address,undefined $(INCLUDES) tests/pad_test.c src/pad.c -o $(OUT)/pad-test
	$(OUT)/pad-test
host-test: pad-test

$(OUT)/duel_core.o $(OUT)/duel_test.o $(OUT)/tutorial.o $(OUT)/recovered_rules.o: include/duel_core.h
