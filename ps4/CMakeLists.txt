# Ms. Pac-Man Maze Madness fuer die PS4. Gebaut von ps4/build.sh im Container; das Spiel wird beim Bauen uebersetzt
# (game/extracted), denn die Konsole fuehrt keinen zur Laufzeit erzeugten Code aus, auf den man sich verlassen koennte.
cmake_minimum_required(VERSION 3.24)
project(mspacman_recomp VERSION 0.4.0 LANGUAGES C CXX ASM)
set(PS4_KIT_NETFS OFF CACHE BOOL "" FORCE)
include($ENV{PS4_KIT}/ps4-kit.cmake)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_compile_options(-ffile-prefix-map=/src=. -ffile-prefix-map=/root=.)
add_compile_definitions(DREAMCOMP_CONSOLE)
set(DREAM_JIT OFF CACHE BOOL "")
set(DREAM_GAME_OPTIMIZATION "-O2" CACHE STRING "")
set(DREAM_BUILD_TESTS OFF CACHE BOOL "")
add_subdirectory(${ROOT}/dreamcomp dreamcomp)
add_subdirectory(${ROOT}/game game)

set(calls ${CMAKE_CURRENT_BINARY_DIR}/vulkan_calls.cpp)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(OUTPUT ${calls}
  COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/vulkan-calls.py ${PS4_MESA_SRC}/include/vulkan/vulkan_core.h ${calls} ${ROOT}/dreamcomp/engine/render
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/vulkan-calls.py VERBATIM)

find_package(SDL3 REQUIRED CONFIG)
# Eigene Bibliothek: das Programm entsteht im Ordner game, und erzeugte Dateien gelten nur in dem Ordner, der sie erzeugt.
add_library(ps4_start STATIC src/main.cpp ${calls})
target_link_libraries(ps4_start PUBLIC Vulkan::Vulkan SDL3::SDL3)
target_include_directories(ps4_start PRIVATE $ENV{PS4_KIT}/runtime)
target_compile_definitions(ps4_start PRIVATE
  "PS4_TITLE=\"Ms. Pac-Man Maze Madness\"" "PS4_VERSION=\"${PROJECT_VERSION}\"" "PS4_DATA_DIR=\"/data/mspacman\"" "PS4_PORT=\"mspacman\"")
set(app mspacman_boot)
target_link_libraries(${app} PRIVATE ps4_start)
set_source_files_properties(${ROOT}/dreamcomp/engine/runtime/boot/boot_main.cpp TARGET_DIRECTORY ${app}
  PROPERTIES COMPILE_DEFINITIONS "main=game_main")
ps4_kit_link_mesa(${app})
target_link_libraries(${app} PRIVATE -lScePad -lSceUserService -lSceAudioOut)
# Die Datei im Paket soll keine Ordnernamen des Rechners enthalten, auf dem sie entstand: create-fself schreibt den Namen
# seiner Eingabe hinein.
function(ps4_kit_add_eboot target)
  set(dir ${target}_eboot)
  add_custom_command(OUTPUT ${dir}/eboot.bin
    COMMAND ${CMAKE_COMMAND} -E make_directory ${dir}
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${target}> ${target}.elf
    COMMAND ${CMAKE_COMMAND} -E env OO_PS4_TOOLCHAIN=${OPENORBIS} ${OPENORBIS}/bin/create-fself
      -in=${target}.elf -out=${dir}/${target}.oelf --eboot ${dir}/eboot.bin --paid ${PS4_PAID} --authinfo ${PS4_AUTH_INFO}
    COMMAND ${CMAKE_COMMAND} -DOELF=${dir}/${target}.oelf -P ${PS4_KIT_DIR}/toolchain/check-oelf.cmake
    DEPENDS ${target} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)
  add_custom_target(${target}_eboot ALL DEPENDS ${dir}/eboot.bin)
endfunction()
ps4_kit_app(${app})
target_link_options(${app} PRIVATE --undefined=statvfs --undefined=fstatvfs --undefined=getaddrinfo)
