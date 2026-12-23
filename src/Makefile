# Leonida Enhanced Edition: everything that ships is built from this repository.
#
#   make         -> leonida-ee.elf = main.c (the program start) + one core per version of the game.
#                   A core is vipatch.c compiled with game/<version>/ on the include path (its patches and addresses),
#                   with the parts it embeds built for the same version, all in obj/<version>/:
#                     radio player (CMake against third_party/onionhen)       -> vi_radio_elf.h
#                     Custom station tool radio/custom/ (nasm + SDK)          -> radiocustom_elf.h
#                     in-game caves radioinject/ri.c, icon.c (host gcc / ld)  -> ri_cave.h, ri_iconhook.h
#                   A version whose data_radio.h says HAS_RADIO 0 gets none of them.
#                   icon/*.rgba (Custom wheel icon)                           -> obj/ri_icon.h, for all
#                   the update check (update_check.c) with BearSSL, ../third_party/bearssl
#                   and checks the cave maps (check_caves.py) and the assembly (port/check_asm.py).
#   make clean   -> removes every build output.
#
# Needs the PS5 Payload SDK (PS5_PAYLOAD_SDK), clang/lld, nasm, xxd, gcc, binutils, cmake, ninja, python3: the image in
# ../build/Dockerfile has all of them (../build/build.sh runs this Makefile in it). Hand-kept, not generated: the patch
# bytes in game/<version>/.
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
CFLAGS := -Wall -Wextra -O2
ICON ?= icon/custom-icon-flat.rgba
ONIONHEN := $(CURDIR)/../third_party/onionhen/source
BEARSSL := ../third_party/bearssl
BEARSSL_O := $(patsubst $(BEARSSL)/src/%.c,obj/bearssl/%.o,$(wildcard $(BEARSSL)/src/*/*.c))

GAMES := $(notdir $(wildcard game/*))
RADIO_GAMES := $(foreach g,$(GAMES),$(if $(shell grep '^\#define HAS_RADIO 1' game/$(g)/data_radio.h),$(g)))
radio_parts = $(addprefix obj/$(1)/,vi_radio_elf.h radiocustom_elf.h ri_cave.h ri_iconhook.h)
RADIO_PARTS := $(foreach g,$(RADIO_GAMES),$(call radio_parts,$(g)))
SHARED_H := $(wildcard *.h radio/*.h)

# The build's number in the log: the first digits of the SHA-256 over everything it is built from here, the same in any checkout.
BUILD_ID := $(shell { ls *.[ch] *.py caves.map Makefile; find game asm gyro hz120 icon port radio radioinject undress baggie -type f \
  -not -path '*/__pycache__/*'; find $(BEARSSL) -name '*.[ch]'; } | LC_ALL=C sort | xargs cat | sha256sum | cut -c1-12)

all: leonida-ee.elf

leonida-ee.elf: obj/main.o obj/update_check.o $(BEARSSL_O) $(GAMES:%=obj/%/core.o) obj/checked
	$(CC) $(CFLAGS) -o $@ $(filter %.o,$^)

obj/checked: $(SHARED_H) $(wildcard *.c *.py port/*.py caves.map game/*/* game/*/asm/* asm/* hz120/* gyro/* undress/* baggie/* radio/custom/* radioinject/*) $(RADIO_PARTS)
	python3 check_caves.py
	python3 port/check_asm.py
	$(if $(RADIO_PARTS),python3 fnv.py --header $(filter %_elf.h,$(RADIO_PARTS)))
	touch $@

obj/build_id: FORCE
	@mkdir -p $(@D)
	@echo '$(BUILD_ID)' | cmp -s - $@ || echo '$(BUILD_ID)' > $@

obj/main.o: main.c $(SHARED_H) obj/build_id
	$(CC) $(CFLAGS) -DBUILD_ID='"$(BUILD_ID)"' -c -o $@ main.c

obj/update_check.o: update_check.c $(SHARED_H)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -I$(BEARSSL)/inc -c -o $@ update_check.c

obj/bearssl/%.o: $(BEARSSL)/src/%.c $(wildcard $(BEARSSL)/inc/*.h $(BEARSSL)/src/*.h)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -I$(BEARSSL)/inc -I$(BEARSSL)/src -c -o $@ $<

obj/ri_icon.h: $(ICON) mk_icon_h.py
	mkdir -p $(@D)
	python3 mk_icon_h.py $(ICON) $@

# The player is built in one folder, one version after the other: only its own two sources depend on the version.
.NOTPARALLEL:
define game_rules
obj/$(1)/core.o: vipatch.c $(SHARED_H) $(wildcard game/$(1)/*.h) obj/ri_icon.h $(if $(filter $(1),$(RADIO_GAMES)),$(call radio_parts,$(1)))
	mkdir -p $$(@D)
	$(CC) $(CFLAGS) -I. -Igame/$(1) -Iobj/$(1) -Iobj -c -o $$@ vipatch.c

obj/$(1)/ri_cave.h obj/$(1)/ri_iconhook.h: $(wildcard radioinject/*) $(wildcard game/$(1)/*.h) game_addr.py
	mkdir -p $$(@D)
	bash radioinject/build.sh game/$(1) obj/$(1)

obj/$(1)/radiocustom.elf: $(wildcard radio/custom/*) $(wildcard game/$(1)/*.h) $(SHARED_H) game_addr.py
	mkdir -p $$(@D)
	bash radio/custom/build.sh game/$(1) obj/$(1)

obj/$(1)/vi-radio.elf: radio/CMakeLists.txt $(SHARED_H) $(wildcard game/$(1)/*.h radio/player/*.[ch] radio/svc/*.[ch] radio/third_party/*)
	mkdir -p $$(@D)
	$(PS5_PAYLOAD_SDK)/bin/prospero-cmake -S $(ONIONHEN) -B $(CURDIR)/obj/radio -G Ninja -DCMAKE_BUILD_TYPE=Release \
	  -DPS5_PAYLOAD_SDK=$(PS5_PAYLOAD_SDK) -DVI_PATCH_RADIO_DIR=$(CURDIR)/radio -DLEONIDA_GAME_DIR=$(CURDIR)/game/$(1) >/dev/null
	ninja -C $(CURDIR)/obj/radio vi_radio
	cp $(CURDIR)/obj/radio/bin/vi-radio.elf $$@

# static: every version's core has its own under the same names
obj/$(1)/vi_radio_elf.h: obj/$(1)/vi-radio.elf
	xxd -i -n vi_radio_elf $$< | sed 's/^unsigned/static &/' > $$@

obj/$(1)/radiocustom_elf.h: obj/$(1)/radiocustom.elf
	xxd -i -n radiocustom_elf $$< | sed 's/^unsigned/static &/' > $$@
endef
$(foreach g,$(GAMES),$(eval $(call game_rules,$(g))))

clean:
	rm -rf obj leonida-ee.elf

.PHONY: all clean FORCE
