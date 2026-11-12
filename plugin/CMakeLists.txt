# Resurrected 09's D2RLoader plugin, 09-rules, on d2rAI-toolkit's shared plugin library (shared/plugin-common).
# Target: D2R 3.3 build 93847 + D2RLoader 1.3.1, PluginSDK 0.4.0 (the toolkit's third_party/PluginSDK).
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
add_subdirectory(${D2R_TOOLKIT_DIR}/shared/plugin-common plugin-common)

# Bump with every release: Shared plugins must match between host and client.
set(R09_RULES_VERSION "0.0.1" CACHE STRING "09-rules PluginInfo::version")
add_library(rules09 SHARED
	09-rules/plugin.cpp
	09-rules/dr_cap.cpp
	09-rules/warlock.cpp
	09-rules/leech.cpp
	09-rules/plugin.rc  # ABI manifest resource: D2RLoader rejects a plugin DLL without it
)
target_link_libraries(rules09 PRIVATE plugin_common)
target_compile_definitions(rules09 PRIVATE R09_PLUGIN_NAME="09-rules" R09_PLUGIN_VERSION="${R09_RULES_VERSION}" R09_MOD_NAME="Resurrected09")
set_target_properties(rules09 PROPERTIES OUTPUT_NAME "09-rules")
if(MSVC)
	target_compile_options(rules09 PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /EHsc /utf-8>)
	set_property(TARGET rules09 PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")  # static CRT, as plugin_common
endif()

# Unit tests: ctest --test-dir plugin/build -C Release
enable_testing()
add_executable(warlock_tests tests/warlock_test.cpp 09-rules/warlock.cpp)
target_include_directories(warlock_tests PRIVATE 09-rules)
target_link_libraries(warlock_tests PRIVATE plugin_common)
if(MSVC)
	target_compile_options(warlock_tests PRIVATE /W4 /permissive- /EHsc /utf-8)
	set_property(TARGET warlock_tests PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()
add_test(NAME warlock_tests COMMAND warlock_tests)
