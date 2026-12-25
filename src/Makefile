# Leonida Enhanced Edition: everything that ships is built from this repository.
#
#   make         -> leonida-ee.elf = main.c (the program start) + player.c (the radio player's process) + one core per
#                   version of the game.
#                   player.c embeds the radio player radio/player/ (obj/vi-radio.elf), one for all versions.
#                   A core is vipatch.c compiled with game/<version>/ on the include path (its patches and addresses),
#                   with the parts it embeds built for the same version, all in obj/<version>/:
#                     in-game cave radioinject/ri.c (host gcc / ld)  -> ri_cave.h
#                   A version whose data_radio.h says HAS_RADIO 0 gets none of them.
#                   icon/*.rgba (Custom wheel icon)                           -> obj/ri_icon.h, for all
#                   the update check (update_check.c) with BearSSL, ../third_party/bearssl
#                   and checks the cave maps (check_caves.py), the assembly (port/check_asm.py) and that nothing depends on
#                   where the console loads the game (port/check_base.py).
#   make TEST=route | TEST=locked -> a test build of identify.h's way for firmware 14.00 and newer, on any firmware. Only from the
#                   command line (a variable of that name in the environment does nothing); its log says so, and its build number too.
#   make clean   -> removes every build output.
#
# Needs the PS5 Payload SDK (PS5_PAYLOAD_SDK), clang/lld, nasm, xxd, gcc, binutils, python3: the image in
# ../build/Dockerfile has all of them (../build/build.sh runs this Makefile in it). Hand-kept, not generated: the patch
# bytes in game/<version>/.
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
CFLAGS := -Wall -Wextra -O2
ICON ?= icon/custom-icon-flat.rgba
BEARSSL := ../third_party/bearssl
BEARSSL_O := $(patsubst $(BEARSSL)/src/%.c,obj/bearssl/%.o,$(wildcard $(BEARSSL)/src/*/*.c))

GAMES := $(notdir $(wildcard game/*))
RADIO_GAMES := $(foreach g,$(GAMES),$(if $(shell grep '^\#define HAS_RADIO 1' game/$(g)/data_radio.h),$(g)))
radio_parts = obj/$(1)/ri_cave.h
RADIO_PARTS := $(foreach g,$(RADIO_GAMES),$(call radio_parts,$(g)))
SHARED_H := $(wildcard *.h radio/*.h)
PLAYER := $(sort $(wildcard radio/player/*.[ch] radio/third_party/*)) radio/game_data.h player.h phys_mem.h proc_list.h

# The build's number in the log: the first digits of the SHA-256 over everything it is built from here, the same in any checkout.
# The image is in it too: another SDK is another build, also for the player.
IMAGE := ../build/Dockerfile
BUILD_ID := $(shell { ls *.[ch] *.py caves.map Makefile; find game asm gyro hz120 icon port radio radioinject undress baggie bagpic -type f \
  -not -path '*/__pycache__/*'; echo $(IMAGE); find $(BEARSSL) -name '*.[ch]'; } | LC_ALL=C sort | xargs cat | sha256sum | cut -c1-12)

TEST_ROUTE_route := 1
TEST_ROUTE_locked := 2
ifeq ($(origin TEST),command line)
  ifeq ($(TEST_ROUTE_$(TEST)),)
    $(error TEST is route or locked)
  endif
  TEST_FLAG := -DTEST_ROUTE=$(TEST_ROUTE_$(TEST))
  BUILD_ID := $(BUILD_ID)-$(TEST)
endif

# The player's own number: a running player with the same one is kept, another one is replaced on the home screen.
PLAYER_ID := $(shell cat $(PLAYER) $(IMAGE) | sha256sum | cut -c1-12)

all: leonida-ee.elf

leonida-ee.elf: obj/main.o obj/player.o obj/quiet.o obj/update_check.o $(BEARSSL_O) $(GAMES:%=obj/%/core.o) obj/checked
	$(CC) $(CFLAGS) -o $@ $(filter %.o,$^)

obj/checked: $(SHARED_H) $(wildcard *.c *.py port/*.py caves.map game/*/* game/*/asm/* asm/* hz120/* gyro/* undress/* baggie/* bagpic/* radioinject/*) $(RADIO_PARTS) obj/vi_radio_elf.h
	python3 check_caves.py
	python3 port/check_asm.py
	python3 port/check_base.py
	python3 fnv.py --header obj/vi_radio_elf.h
	touch $@

obj/build_id: FORCE
	@mkdir -p $(@D)
	@echo '$(BUILD_ID)' | cmp -s - $@ || echo '$(BUILD_ID)' > $@

obj/main.o: main.c $(SHARED_H) obj/build_id
	$(CC) $(CFLAGS) $(TEST_FLAG) -DBUILD_ID='"$(BUILD_ID)"' -c -o $@ main.c

obj/player.o: player.c $(SHARED_H) obj/vi_radio_elf.h
	$(CC) $(CFLAGS) -DPLAYER_ID='"$(PLAYER_ID)"' -Iobj -c -o $@ player.c

obj/vi-radio.elf: $(PLAYER) Makefile $(IMAGE)
	mkdir -p $(@D)
	$(CC) -Wall -Wextra -Wno-unused-function -O3 -march=znver2 -DNDEBUG -DPLAYER_ID='"$(PLAYER_ID)"' -I. \
	  -ffunction-sections -fdata-sections -Wl,--gc-sections -s -o $@ $(filter %.c,$(wildcard radio/player/*.c))

obj/vi_radio_elf.h: obj/vi-radio.elf
	xxd -i -n vi_radio_elf $< | sed 's/^unsigned/static const &/' > $@

obj/quiet.o: quiet.c $(SHARED_H)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ quiet.c

obj/update_check.o: update_check.c $(SHARED_H)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -I$(BEARSSL)/inc -c -o $@ update_check.c

obj/bearssl/%.o: $(BEARSSL)/src/%.c $(wildcard $(BEARSSL)/inc/*.h $(BEARSSL)/src/*.h)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -I$(BEARSSL)/inc -I$(BEARSSL)/src -c -o $@ $<

obj/ri_icon.h: $(ICON) mk_icon_h.py
	mkdir -p $(@D)
	python3 mk_icon_h.py $(ICON) $@ RI_ICON_RGBA

BAGPICS := $(sort $(wildcard bagpic/*.rgba))
obj/bagpic_rgba.h: $(BAGPICS) mk_icon_h.py
	mkdir -p $(@D)
	for p in $(BAGPICS); do python3 mk_icon_h.py $$p $@.part BAGPIC_$$(basename $$p .rgba | tr a-z A-Z) >&2 && cat $@.part || exit 1; done > $@.all
	rm $@.part; mv $@.all $@

define game_rules
obj/$(1)/core.o: vipatch.c $(SHARED_H) $(wildcard game/$(1)/*.h) obj/ri_icon.h obj/bagpic_rgba.h $(if $(filter $(1),$(RADIO_GAMES)),$(call radio_parts,$(1)))
	mkdir -p $$(@D)
	$(CC) $(CFLAGS) -I. -Igame/$(1) -Iobj/$(1) -Iobj -c -o $$@ vipatch.c

obj/$(1)/ri_cave.h: $(wildcard radioinject/*) $(wildcard game/$(1)/*.h) game_addr.py
	mkdir -p $$(@D)
	bash radioinject/build.sh game/$(1) obj/$(1)
endef
$(foreach g,$(GAMES),$(eval $(call game_rules,$(g))))

clean:
	rm -rf obj leonida-ee.elf

.PHONY: all clean FORCE
