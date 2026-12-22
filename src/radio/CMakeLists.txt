# Radio player (vi-radio.elf) and its SceShellUI speaker service, built against the OnionHEN libraries vendored in
# third_party/onionhen (process, platform, ELF loader, NineS). Not a project of its own: the Makefile configures
# third_party/onionhen/source with -DVI_PATCH_RADIO_DIR=<this folder>, which adds this directory, and
# -DLEONIDA_GAME_DIR=<game/version folder>, whose addresses the player is built with.
#
# Release build (-O3 -DNDEBUG), sections plus --gc-sections, the link order below: with these flags and OnionHEN
# 570dc82, VI-Patch 1.9.2's committed player and service were rebuilt byte for byte.
cmake_minimum_required(VERSION 3.20)
project(vi_radio C)
onion_module_prologue(C_STANDARD 11)
onion_output_dirs()

set(VI_PATCH_RADIO_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(CMAKE_C_FLAGS "${ONION_PS5_TARGET_FLAGS_MARCH} -fPIC -fPIE -Wall -ffunction-sections -fdata-sections")

set(VR_SVC_ELF_PATH "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/vi_radio_svc.elf")

# Speaker service: injected into SceShellUI by Inject_Toolbox (libNineS), embedded into the player with .incbin.
add_executable(vi_radio_svc "${VI_PATCH_RADIO_DIR}/svc/vi_radio_svc.c")
set_target_properties(vi_radio_svc PROPERTIES OUTPUT_NAME "vi_radio_svc.elf")
target_link_options(vi_radio_svc PRIVATE "-Wl,--gc-sections" "-Wl,--icf=safe")
target_link_libraries(vi_radio_svc PRIVATE kernel_sys)
onion_strip_debug(vi_radio_svc)

# Player.
add_executable(vi_radio
	"${VI_PATCH_RADIO_DIR}/player/vi_radio.c"
	"${VI_PATCH_RADIO_DIR}/player/decoders.c"
	"${VI_PATCH_RADIO_DIR}/svc/vr_inject.c")
set_target_properties(vi_radio PROPERTIES OUTPUT_NAME "vi-radio.elf")
target_link_options(vi_radio PRIVATE "-Wl,--gc-sections" "-Wl,--icf=safe")
target_compile_definitions(vi_radio PRIVATE VR_SVC_ELF="${VR_SVC_ELF_PATH}")
set_source_files_properties("${VI_PATCH_RADIO_DIR}/svc/vr_inject.c" PROPERTIES OBJECT_DEPENDS "${VR_SVC_ELF_PATH}")
add_dependencies(vi_radio vi_radio_svc)
target_include_directories(vi_radio PRIVATE
	"${VI_PATCH_RADIO_DIR}/.."
	"${LEONIDA_GAME_DIR}"
	"${PROJECT_ROOT}/libonion_proc/include"
	"${PROJECT_ROOT}/libonion_platform/include")
target_link_libraries(vi_radio PRIVATE NineS onion_proc onion_platform onion_elfldr kernel_sys)
onion_strip_debug(vi_radio)
