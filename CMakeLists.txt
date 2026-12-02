cmake_minimum_required(VERSION 3.16)
project(PortWarsConquest VERSION 0.16.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(PW_BUILD_TESTS "Compilar testes" ON)
option(PW_BUILD_GAME "Compilar o executavel do jogo (SDL2)" ON)

# ---------------------------------------------------------------- dependencias
set(TP ${CMAKE_SOURCE_DIR}/third_party)
if(WIN32 AND EXISTS ${TP}/SDL2-2.32.10)
  set(SDL2_DIR_VC ${TP}/SDL2-2.32.10)
  set(SDL2IMG_DIR_VC ${TP}/SDL2_image-2.8.12)
  set(SDL2MIX_DIR_VC ${TP}/SDL2_mixer-2.8.2)
  add_library(SDL2::SDL2 SHARED IMPORTED)
  set_target_properties(SDL2::SDL2 PROPERTIES IMPORTED_LOCATION ${SDL2_DIR_VC}/lib/x64/SDL2.dll
    IMPORTED_IMPLIB ${SDL2_DIR_VC}/lib/x64/SDL2.lib INTERFACE_INCLUDE_DIRECTORIES ${SDL2_DIR_VC}/include)
  add_library(SDL2::SDL2main STATIC IMPORTED)
  set_target_properties(SDL2::SDL2main PROPERTIES IMPORTED_LOCATION ${SDL2_DIR_VC}/lib/x64/SDL2main.lib)
  add_library(SDL2_image::SDL2_image SHARED IMPORTED)
  set_target_properties(SDL2_image::SDL2_image PROPERTIES IMPORTED_LOCATION ${SDL2IMG_DIR_VC}/lib/x64/SDL2_image.dll
    IMPORTED_IMPLIB ${SDL2IMG_DIR_VC}/lib/x64/SDL2_image.lib INTERFACE_INCLUDE_DIRECTORIES ${SDL2IMG_DIR_VC}/include)
  add_library(SDL2_mixer::SDL2_mixer SHARED IMPORTED)
  set_target_properties(SDL2_mixer::SDL2_mixer PROPERTIES IMPORTED_LOCATION ${SDL2MIX_DIR_VC}/lib/x64/SDL2_mixer.dll
    IMPORTED_IMPLIB ${SDL2MIX_DIR_VC}/lib/x64/SDL2_mixer.lib INTERFACE_INCLUDE_DIRECTORIES ${SDL2MIX_DIR_VC}/include)
  # so PNG e WAV sao usados: as DLLs opcionais (webp, ogg, opus...) nao sao necessarias
  set(PW_RUNTIME_DLLS ${SDL2_DIR_VC}/lib/x64/SDL2.dll ${SDL2IMG_DIR_VC}/lib/x64/SDL2_image.dll ${SDL2MIX_DIR_VC}/lib/x64/SDL2_mixer.dll)
else()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2 SDL2_image SDL2_mixer)
  add_library(SDL2::SDL2 ALIAS PkgConfig::SDL2)
endif()

# ENet compilado junto (biblioteca pequena, licenca MIT)
set(ENET_DIR ${TP}/enet-1.3.18)
add_library(enet STATIC ${ENET_DIR}/callbacks.c ${ENET_DIR}/compress.c ${ENET_DIR}/host.c ${ENET_DIR}/list.c
  ${ENET_DIR}/packet.c ${ENET_DIR}/peer.c ${ENET_DIR}/protocol.c ${ENET_DIR}/unix.c ${ENET_DIR}/win32.c)
target_include_directories(enet PUBLIC ${ENET_DIR}/include)
if(WIN32)
  target_link_libraries(enet PUBLIC ws2_32 winmm)
else()
  target_compile_definitions(enet PRIVATE HAS_SOCKLEN_T=1 HAS_FCNTL=1 HAS_POLL=1 HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1
    HAS_INET_PTON=1 HAS_INET_NTOP=1 HAS_MSGHDR_FLAGS=1)
endif()

# ---------------------------------------------------------------- nucleo (sem SDL)
set(CORE_SRC
  src/core/json.cpp src/core/log.cpp src/core/crash.cpp src/core/paths.cpp src/core/loc.cpp
  src/game/balance.cpp src/game/map.cpp src/game/physics.cpp src/game/combat.cpp src/game/powers.cpp src/game/bot_arena.cpp src/game/units.cpp
  src/game/structures.cpp src/game/bot.cpp src/game/boss.cpp src/game/jungle.cpp src/game/items.cpp src/game/sim.cpp src/game/snapshot.cpp
  src/net/net.cpp src/net/session.cpp src/net/online.cpp src/server/server.cpp src/save/save.cpp src/headless.cpp)
add_library(pwcore STATIC ${CORE_SRC})
target_include_directories(pwcore PUBLIC src include)
target_link_libraries(pwcore PUBLIC enet)
if(MSVC)
  target_compile_options(pwcore PRIVATE /W3 /utf-8)
  target_compile_definitions(pwcore PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
  target_compile_options(pwcore PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

add_executable(portwars_headless src/headless_main.cpp)
target_link_libraries(portwars_headless PRIVATE pwcore)

add_executable(portwars_server src/server/main.cpp)
target_link_libraries(portwars_server PRIVATE pwcore)

# ---------------------------------------------------------------- jogo
if(PW_BUILD_GAME)
set(GAME_SRC
  src/main.cpp src/app.cpp src/rendering/gfx.cpp src/rendering/hero_skins.cpp src/rendering/world_render.cpp src/rendering/sanctuary_render.cpp src/rendering/particles.cpp
  src/rendering/fx_assets.cpp src/rendering/fx_effects.cpp src/rendering/powers_fx.cpp
  src/input/input.cpp src/audio/audio.cpp src/ui/menus.cpp src/ui/hud.cpp src/ui/vkeyboard.cpp src/ui/pointer.cpp)
add_executable(portwarsconquest ${GAME_SRC})
target_link_libraries(portwarsconquest PRIVATE pwcore SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer)
if(WIN32)
  target_link_libraries(portwarsconquest PRIVATE SDL2::SDL2main)
  set_target_properties(portwarsconquest PROPERTIES WIN32_EXECUTABLE OFF)
  target_compile_options(portwarsconquest PRIVATE /utf-8)
  foreach(dll ${PW_RUNTIME_DLLS} ${PW_OPTIONAL_DLLS})
    add_custom_command(TARGET portwarsconquest POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${dll} $<TARGET_FILE_DIR:portwarsconquest>)
  endforeach()
endif()
endif()

# ---------------------------------------------------------------- testes
if(PW_BUILD_TESTS)
  add_executable(pwtests tests/tests.cpp)
  target_link_libraries(pwtests PRIVATE pwcore)
  if(MSVC)
    target_compile_options(pwtests PRIVATE /utf-8)
  endif()
endif()
