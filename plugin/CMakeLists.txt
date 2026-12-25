# Era of Destruction's D2RLoader plugin, 09-rules, on d2rAI-toolkit's shared plugin library (shared/plugin-common).
# Target: D2RLoader 1.3.1's game image (stamp 0x6ab3782c, D2R 3.3 build 93847 code) with D2R 3.4 data; PluginSDK 0.4.0 at plugin ABI 4 (../third_party/PluginSDK).
#
# Build:  powershell -ExecutionPolicy Bypass -File plugin\build.ps1
# Output: plugin/build/Release/09-rules.dll (mod.json "plugins": modkit install copies it into the mod).
cmake_minimum_required(VERSION 3.29)
project(resurrected09_plugins LANGUAGES CXX RC)

# The toolkit finder (toolkit docs/toolkit-finder.md): D2R_TOOLKIT, else the d2rAI-toolkit beside this project or a
# parent folder (worktrees included); warns when it is not at the commit in ../toolkit.version.
if(DEFINED ENV{D2R_TOOLKIT})
	list(APPEND CMAKE_MODULE_PATH "$ENV{D2R_TOOLKIT}/cmake")
else()
	set(_d "${CMAKE_CURRENT_SOURCE_DIR}")
	while(NOT EXISTS "${_d}/d2rAI-toolkit/cmake/FindD2rToolkit.cmake")
		get_filename_component(_p "${_d}" DIRECTORY)
		if(_p STREQUAL _d)
			message(FATAL_ERROR "d2rAI-toolkit not found: set D2R_TOOLKIT")
		endif()
		set(_d "${_p}")
	endwhile()
	list(APPEND CMAKE_MODULE_PATH "${_d}/d2rAI-toolkit/cmake")
endif()
find_package(D2rToolkit REQUIRED)
# This repo's own SDK pin, not the toolkit's: the toolkit's is plugin ABI 5 and D2RLoader 1.3.1 loads up to ABI 4.
# A plain variable, so it also wins over the path an older build folder cached.
set(PLUGIN_COMMON_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/PluginSDK")
if(NOT EXISTS "${PLUGIN_COMMON_SDK_DIR}/CMakeLists.txt")
	message(FATAL_ERROR "PluginSDK missing: run `git submodule update --init third_party/PluginSDK`")
endif()
add_subdirectory(${D2R_TOOLKIT_DIR}/shared/plugin-common plugin-common)

# Bump with every release: Shared plugins must match between host and client.
set(R09_RULES_VERSION "0.1.0-alpha" CACHE STRING "09-rules PluginInfo::version")
# Every 09-rules/*.cpp is a source: a rule ticket adds its file and edits no CMake.
file(GLOB R09_RULES_SOURCES CONFIGURE_DEPENDS 09-rules/*.cpp)
include(ModkitPlugin)  # the toolkit's modkit_add_plugin()
modkit_add_plugin(09-rules VERSION "${R09_RULES_VERSION}" MOD Resurrected09
	SOURCES ${R09_RULES_SOURCES} 09-rules/plugin.rc)  # plugin.rc: ABI manifest, D2RLoader rejects a DLL without it

# The loot filter and its settings page come built; plugin/loot-filter/pin.json names the source of each.
set(LOOT_FILTER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/loot-filter")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LOOT_FILTER_DIR}/pin.json")
file(READ "${LOOT_FILTER_DIR}/pin.json" pin_json)
foreach(dll loot-filter.dll aa-settings-host.dll)
	string(JSON pinned_sha256 GET "${pin_json}" plugins ${dll} sha256)
	file(SHA256 "${LOOT_FILTER_DIR}/${dll}" dll_sha256)
	if(NOT dll_sha256 STREQUAL pinned_sha256)
		message(FATAL_ERROR "${dll} is not the build pin.json names: ${dll_sha256}")
	endif()
	configure_file("${LOOT_FILTER_DIR}/${dll}" "${CMAKE_CURRENT_BINARY_DIR}/Release/${dll}" COPYONLY)
endforeach()

# Unit tests: ctest --test-dir plugin/build -C Release
# Convention: one .cpp per part. tests/<part>_test.cpp builds against 09-rules/<part>.cpp plus plugin_common and runs as
# ctest <part>_tests. <part> is the FILE name (crushing_blow, corpse_exp), not the one-word off-switch name (crushblow,
# corpseexp). Configure fails when 09-rules/<part>.cpp is missing. A part split over several files would need its own
# 09-rules/<part>/*.cpp glob here; none does.
# Found by glob (CONFIGURE_DEPENDS): a rule ticket adds its test file and edits no CMake. A bare `cmake --build` does not
# re-glob, so after adding a test file run it twice (the first run reconfigures, the second builds the new test), or run
# `cmake -S plugin -B plugin/build` first.
enable_testing()
file(GLOB R09_TEST_SOURCES CONFIGURE_DEPENDS tests/*_test.cpp)
foreach(test_source ${R09_TEST_SOURCES})
	get_filename_component(part "${test_source}" NAME_WE)
	string(REGEX REPLACE "_test$" "" part "${part}")
	if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/09-rules/${part}.cpp")
		message(FATAL_ERROR "${test_source}: no 09-rules/${part}.cpp. Convention: tests/<part>_test.cpp tests 09-rules/<part>.cpp, "
			"one .cpp per part, named after the file (crushing_blow_test.cpp), not the off-switch word (crushblow).")
	endif()
	set(test_target "${part}_tests")
	add_executable(${test_target} ${test_source} 09-rules/${part}.cpp)
	target_include_directories(${test_target} PRIVATE 09-rules)
	target_link_libraries(${test_target} PRIVATE plugin_common)
	if(MSVC)
		target_compile_options(${test_target} PRIVATE /W4 /permissive- /EHsc /utf-8)
		set_property(TARGET ${test_target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
	endif()
	add_test(NAME ${test_target} COMMAND ${test_target})
endforeach()
