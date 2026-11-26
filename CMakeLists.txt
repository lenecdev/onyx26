cmake_minimum_required(VERSION 3.24)
project(onyx VERSION 0.1.0 LANGUAGES CXX)

option(ONYX_DIAGNOSTICS "Compile optional GPU timing and depth probes" OFF)
add_compile_definitions(ONYX_DIAGNOSTICS=$<BOOL:${ONYX_DIAGNOSTICS}>)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(FetchContent)
find_package(Threads REQUIRED)
find_package(JNI REQUIRED COMPONENTS JVM)
find_package(Java 25 REQUIRED COMPONENTS Development)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ONYX_MINECRAFT_JAR "" CACHE FILEPATH "Stock Minecraft 26.2 client JAR for compiling the screen adapter and verification")
if(NOT EXISTS "${ONYX_MINECRAFT_JAR}")
  message(FATAL_ERROR "Set ONYX_MINECRAFT_JAR to the stock Minecraft 26.2 client.jar to compile the screen adapter.")
endif()
get_filename_component(MINECRAFT_ARTIFACT_DIR "${ONYX_MINECRAFT_JAR}" DIRECTORY)

if(CMAKE_HOST_WIN32)
  set(JAVA_PATH_SEPARATOR ";")
else()
  set(JAVA_PATH_SEPARATOR ":")
endif()
set(MINECRAFT_CLASSPATH "${ONYX_MINECRAFT_JAR}${JAVA_PATH_SEPARATOR}${MINECRAFT_ARTIFACT_DIR}/*")
set(MENU_CLASS ${CMAKE_CURRENT_BINARY_DIR}/bridge/dev/onyx/bridge/MenuScreen.class)
set(MENU_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/menu_bytes.hpp)
add_custom_command(OUTPUT ${MENU_CLASS}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/bridge ${CMAKE_CURRENT_SOURCE_DIR}/java/dev/onyx/bridge/MenuScreen.java
  DEPENDS java/dev/onyx/bridge/MenuScreen.java "${ONYX_MINECRAFT_JAR}" VERBATIM)
add_custom_command(OUTPUT ${MENU_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py ${MENU_CLASS} ${MENU_HEADER} menu_bytes
  DEPENDS ${MENU_CLASS} tools/embed_class.py VERBATIM)
set(BRIDGE_CLASS ${CMAKE_CURRENT_BINARY_DIR}/bridge/dev/onyx/bridge/NativeBridge.class)
set(BRIDGE_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/bridge_bytes.hpp)
set(AURA_TRANSFORM_CLASS ${CMAKE_CURRENT_BINARY_DIR}/bridge/dev/onyx/bridge/AuraTransform.class)
set(AURA_TRANSFORM_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/aura_transform_bytes.hpp)
add_custom_command(OUTPUT ${BRIDGE_CLASS} ${AURA_TRANSFORM_CLASS}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -d ${CMAKE_CURRENT_BINARY_DIR}/bridge
          ${CMAKE_CURRENT_SOURCE_DIR}/java/dev/onyx/bridge/NativeBridge.java
          ${CMAKE_CURRENT_SOURCE_DIR}/java/dev/onyx/bridge/AuraTransform.java
  DEPENDS java/dev/onyx/bridge/NativeBridge.java java/dev/onyx/bridge/AuraTransform.java VERBATIM)
add_custom_command(OUTPUT ${AURA_TRANSFORM_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
    ${AURA_TRANSFORM_CLASS} ${AURA_TRANSFORM_HEADER} aura_transform_bytes
  DEPENDS ${AURA_TRANSFORM_CLASS} tools/embed_class.py VERBATIM)



set(AURA_NAMES NoRenderAccess AuraBridge ScaffoldAccess LagAccess FastMineAccess BedBreakerAccess DepositAccess ChestStealerAccess InventoryAccess InventoryIcons AimbotAccess PacketLogAccess StasisAccess MovementAccess GameAccess BoxesAccess BlockEspAccess BlockFinderAccess BlockOverlayAccess BedPlatesAccess ArrowsAccess TrajectoryPhysics TrajectoryAccess JumpCirclesAccess FogAccess ZoomAccess CameraAccess SkyboxAccess AmbienceAccess WeatherAccess EspAccess GlowAccess TargetEspAccess BackgroundAccess AccountProxy AccountAvatar AccountIo AccountSession LegacyPack HypixelGuiAccess GuiAnimationsFade GuiAnimationsAccess GuiAnimationsStatus HandAttackClock HandAccess HudLayoutAccess)
add_executable(onyx_projectile_test EXCLUDE_FROM_ALL tools/projectile_test.cpp)
target_include_directories(onyx_projectile_test PRIVATE src)
add_custom_target(check_projectile
  COMMAND $<TARGET_FILE:onyx_projectile_test>
  DEPENDS onyx_projectile_test VERBATIM)

add_library(onyx_scaffold_core STATIC
  src/gameplay/scaffold/planner.cpp src/gameplay/scaffold/techniques.cpp
  src/gameplay/scaffold/features.cpp src/gameplay/scaffold/timing.cpp
  src/gameplay/scaffold/session.cpp src/gameplay/safewalk/predict.cpp)
target_include_directories(onyx_scaffold_core PUBLIC src)
set_target_properties(onyx_scaffold_core PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
if(MSVC)
  target_compile_options(onyx_scaffold_core PRIVATE /W4 /fp:strict)
else()
  target_compile_options(onyx_scaffold_core PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)
endif()
add_executable(onyx_scaffold_rotation_test EXCLUDE_FROM_ALL tools/scaffold_rotation_test.cpp)
target_link_libraries(onyx_scaffold_rotation_test PRIVATE onyx_scaffold_core)
if(MSVC)
  target_compile_options(onyx_scaffold_rotation_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_scaffold_rotation_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_scaffold_rotation
  COMMAND $<TARGET_FILE:onyx_scaffold_rotation_test>
  DEPENDS onyx_scaffold_rotation_test VERBATIM)
add_library(onyx_gameplay STATIC src/gameplay/aimbot.cpp src/gameplay/bedbreaker.cpp src/gameplay/aura.cpp src/gameplay/aura_support.cpp src/gameplay/aura_bridge.cpp src/gameplay/autoblock.cpp src/gameplay/lag.cpp src/gameplay/scaffold/runtime.cpp)
target_link_libraries(onyx_gameplay PUBLIC onyx_scaffold_core)
target_include_directories(onyx_gameplay PUBLIC src ${JNI_INCLUDE_DIRS} PRIVATE include)
set_target_properties(onyx_gameplay PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

if(MSVC)
  target_compile_options(onyx_gameplay PRIVATE /W4 /fp:strict)
else()
  target_compile_options(onyx_gameplay PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)
endif()
set(AURA_SOURCES)
set(AURA_CLASSES)
foreach(NAME IN LISTS AURA_NAMES)
  list(APPEND AURA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/java/dev/onyx/bridge/${NAME}.java)
  list(APPEND AURA_CLASSES ${CMAKE_CURRENT_BINARY_DIR}/bridge/dev/onyx/bridge/${NAME}.class)
endforeach()
set(AURA_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/aura_bytes.hpp)
add_custom_command(OUTPUT ${AURA_CLASSES}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/bridge ${AURA_SOURCES}
  DEPENDS ${AURA_SOURCES} ${BRIDGE_CLASS} ${MENU_CLASS} "${ONYX_MINECRAFT_JAR}" VERBATIM)
add_custom_command(OUTPUT ${AURA_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_aura.py
    ${CMAKE_CURRENT_BINARY_DIR}/bridge ${AURA_HEADER} ${AURA_NAMES}
  DEPENDS ${AURA_CLASSES} tools/embed_aura.py VERBATIM)
add_custom_command(OUTPUT ${BRIDGE_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py ${BRIDGE_CLASS} ${BRIDGE_HEADER}
  DEPENDS ${BRIDGE_CLASS} tools/embed_class.py VERBATIM)
add_library(onyx_jvm_hook STATIC src/jvm_hook.cpp ${BRIDGE_HEADER} ${AURA_TRANSFORM_HEADER})
target_include_directories(onyx_jvm_hook PUBLIC src ${JNI_INCLUDE_DIRS} PRIVATE include ${CMAKE_CURRENT_BINARY_DIR}/generated)
set_target_properties(onyx_jvm_hook PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)


set(BED_FIXTURE_DIR ${CMAKE_CURRENT_BINARY_DIR}/bed-fixture)
set(BED_FIXTURE_CLASS ${BED_FIXTURE_DIR}/BedBreakerFixture.class)
set(GAMEPLAY_TRANSFORM_TEST ${BED_FIXTURE_DIR}/GameplayTransformTest.class)
add_custom_command(OUTPUT ${BED_FIXTURE_CLASS} ${GAMEPLAY_TRANSFORM_TEST}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${BED_FIXTURE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tools/BedBreakerFixture.java ${CMAKE_CURRENT_SOURCE_DIR}/tools/GameplayTransformTest.java
  DEPENDS tools/BedBreakerFixture.java tools/GameplayTransformTest.java ${AURA_TRANSFORM_CLASS} VERBATIM)
add_custom_target(onyx_bed_fixture DEPENDS ${BED_FIXTURE_CLASS} ${GAMEPLAY_TRANSFORM_TEST} ${AURA_CLASSES})
add_executable(onyx_bedbreaker_test EXCLUDE_FROM_ALL tools/bedbreaker_test.cpp)
target_include_directories(onyx_bedbreaker_test PRIVATE include)
target_link_libraries(onyx_bedbreaker_test PRIVATE onyx_gameplay JNI::JVM)
add_dependencies(onyx_bedbreaker_test onyx_bed_fixture)
if(MSVC)
  target_compile_options(onyx_bedbreaker_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_bedbreaker_test PRIVATE -UNDEBUG)
endif()

file(GLOB BED_RUNTIME_JARS CONFIGURE_DEPENDS "${MINECRAFT_ARTIFACT_DIR}/*.jar")
list(JOIN BED_RUNTIME_JARS "${JAVA_PATH_SEPARATOR}" BED_RUNTIME_CLASSPATH)
add_custom_target(onyx_check_bedbreaker
  COMMAND $<TARGET_FILE:onyx_bedbreaker_test> "${BED_FIXTURE_DIR}${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${BED_RUNTIME_CLASSPATH}"
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${BED_FIXTURE_DIR}${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    GameplayTransformTest "${ONYX_MINECRAFT_JAR}"
  DEPENDS onyx_bedbreaker_test VERBATIM)

set(AIM_FIXTURE_CLASS ${BED_FIXTURE_DIR}/AimbotFixture.class)
add_custom_command(OUTPUT ${AIM_FIXTURE_CLASS}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -d ${BED_FIXTURE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tools/AimbotFixture.java
  DEPENDS tools/AimbotFixture.java VERBATIM)
add_custom_target(onyx_aim_fixture DEPENDS ${AIM_FIXTURE_CLASS} ${AURA_CLASSES})
add_executable(onyx_aimbot_test EXCLUDE_FROM_ALL tools/aimbot_test.cpp)
target_link_libraries(onyx_aimbot_test PRIVATE onyx_gameplay JNI::JVM)
target_include_directories(onyx_aimbot_test PRIVATE include)
add_dependencies(onyx_aimbot_test onyx_aim_fixture)
if(MSVC)
  target_compile_options(onyx_aimbot_test PRIVATE /UNDEBUG)
  target_compile_options(onyx_projectile_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_aimbot_test PRIVATE -UNDEBUG)
  target_compile_options(onyx_projectile_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_aimbot
  COMMAND $<TARGET_FILE:onyx_aimbot_test> "${BED_FIXTURE_DIR}${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${BED_RUNTIME_CLASSPATH}"
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/aimbot-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/FireballAimbotTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/aimbot-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" FireballAimbotTest
  DEPENDS onyx_aimbot_test VERBATIM)


FetchContent_Declare(imgui URL https://codeload.github.com/ocornut/imgui/tar.gz/f5befd2d29e66809cd1110a152e375a7f1981f06)
FetchContent_Declare(vulkan_headers URL https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/e5323cdea4ed92dfe825397f6047b8604a40423c)
FetchContent_MakeAvailable(imgui vulkan_headers)
add_library(onyx_imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(onyx_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(onyx_imgui PUBLIC Vulkan::Headers)
target_compile_definitions(onyx_imgui PUBLIC IMGUI_IMPL_VULKAN_NO_PROTOTYPES VK_NO_PROTOTYPES)
set_target_properties(onyx_imgui PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)




foreach(legacy_font_option IN ITEMS ONYX_FONT ONYX_FONT_BOLD ONYX_FONT_MARK ONYX_INTRO_FONT)
  unset(${legacy_font_option} CACHE)
endforeach()


set(CLIENT_FONT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Medium.otf")
set(CLIENT_BOLD_FONT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Bold.otf")
foreach(font_file IN ITEMS "${CLIENT_FONT_FILE}" "${CLIENT_BOLD_FONT_FILE}")
  if(NOT EXISTS "${font_file}")
    message(FATAL_ERROR "Required bundled Inter font is missing: ${font_file}")
  endif()
endforeach()
set(CLIENT_FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/client_font_bytes.hpp)
add_custom_command(OUTPUT ${CLIENT_FONT_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
    "${CLIENT_FONT_FILE}" ${CLIENT_FONT_HEADER} client_font_bytes
  DEPENDS "${CLIENT_FONT_FILE}" tools/embed_class.py VERBATIM)
set(CLIENT_BOLD_FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/client_bold_font_bytes.hpp)
add_custom_command(OUTPUT ${CLIENT_BOLD_FONT_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
    "${CLIENT_BOLD_FONT_FILE}" ${CLIENT_BOLD_FONT_HEADER} client_bold_font_bytes
  DEPENDS "${CLIENT_BOLD_FONT_FILE}" tools/embed_class.py VERBATIM)
set(CLIENT_MARK_FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/client_mark_font_bytes.hpp)
add_custom_command(OUTPUT ${CLIENT_MARK_FONT_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
    "${CLIENT_BOLD_FONT_FILE}" ${CLIENT_MARK_FONT_HEADER} client_mark_font_bytes
  DEPENDS "${CLIENT_BOLD_FONT_FILE}" tools/embed_class.py VERBATIM)

set(ICON_HEADERS "")
foreach(icon singleplayer multiplayer options quit)
  set(_icon_header ${CMAKE_CURRENT_BINARY_DIR}/generated/icon_${icon}_bytes.hpp)
  add_custom_command(OUTPUT ${_icon_header}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
      ${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/${icon}.mask ${_icon_header} icon_${icon}_bytes
    DEPENDS assets/icons/${icon}.mask tools/embed_class.py VERBATIM)
  list(APPEND ICON_HEADERS ${_icon_header})
endforeach()

set(POINTER_HEADERS "")
foreach(pointer outline solid chevron)
  set(_pointer_header ${CMAKE_CURRENT_BINARY_DIR}/generated/pointer_${pointer}_bytes.hpp)
  add_custom_command(OUTPUT ${_pointer_header}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
      ${CMAKE_CURRENT_SOURCE_DIR}/assets/pointers/${pointer}.la ${_pointer_header} pointer_${pointer}_bytes
    DEPENDS assets/pointers/${pointer}.la tools/embed_class.py VERBATIM)
  list(APPEND POINTER_HEADERS ${_pointer_header})
endforeach()
set(INTRO_LOGO_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/intro_logo_bytes.hpp)
add_custom_command(OUTPUT ${INTRO_LOGO_HEADER}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/intro_logo.rgba ${INTRO_LOGO_HEADER} intro_logo_bytes
  DEPENDS assets/intro_logo.rgba tools/embed_class.py VERBATIM)
add_library(onyx_menu STATIC src/menu_ui.cpp src/inventory_editor.cpp src/home_ui.cpp src/accounts_ui.cpp src/boxes_ui.cpp src/block_esp_ui.cpp src/esp_ui.cpp src/bed_plates_ui.cpp src/arrows_ui.cpp src/block_overlay_ui.cpp src/jump_circles_ui.cpp src/hypixel_gui/model.cpp src/hypixel_gui/buyer.cpp src/hypixel_gui/ui.cpp)

target_include_directories(onyx_menu PUBLIC src include)
target_link_libraries(onyx_menu PUBLIC onyx_imgui)
set_target_properties(onyx_menu PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

set(LABEL_FIXTURE_DIR ${CMAKE_CURRENT_BINARY_DIR}/label-fixture)
set(LABEL_FIXTURE_CLASS ${LABEL_FIXTURE_DIR}/LabelSnapshotFixture.class)
add_custom_command(OUTPUT ${LABEL_FIXTURE_CLASS}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${MINECRAFT_CLASSPATH}"
    -d ${LABEL_FIXTURE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tools/LabelSnapshotFixture.java
  DEPENDS tools/LabelSnapshotFixture.java "${ONYX_MINECRAFT_JAR}" VERBATIM)
add_custom_target(onyx_label_fixture DEPENDS ${LABEL_FIXTURE_CLASS})
add_executable(onyx_label_source_test EXCLUDE_FROM_ALL tools/label_source_test.cpp src/menu_input.cpp)
target_include_directories(onyx_label_source_test PRIVATE src include)
target_link_libraries(onyx_label_source_test PRIVATE JNI::JVM Vulkan::Headers)
add_dependencies(onyx_label_source_test onyx_label_fixture)
if(MSVC)
  target_compile_options(onyx_label_source_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_label_source_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_labels
  COMMAND $<TARGET_FILE:onyx_label_source_test> "${LABEL_FIXTURE_DIR}${JAVA_PATH_SEPARATOR}${ONYX_MINECRAFT_JAR}"
  DEPENDS onyx_label_source_test VERBATIM)

add_executable(onyx_plates_test EXCLUDE_FROM_ALL tools/plates_test.cpp ${CLIENT_FONT_HEADER} ${CLIENT_BOLD_FONT_HEADER} ${POINTER_HEADERS})
target_include_directories(onyx_plates_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(onyx_plates_test PRIVATE onyx_menu)

if(MSVC)
  target_compile_options(onyx_plates_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_plates_test PRIVATE -UNDEBUG)
endif()

add_executable(onyx_hypixel_gui_test EXCLUDE_FROM_ALL tools/hypixel_gui_test.cpp src/hypixel_gui/model.cpp src/hypixel_gui/buyer.cpp)
target_include_directories(onyx_hypixel_gui_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_hypixel_gui_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_hypixel_gui_test PRIVATE -UNDEBUG)
endif()

add_executable(onyx_free_camera_test EXCLUDE_FROM_ALL tools/free_camera_test.cpp)
target_include_directories(onyx_free_camera_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_free_camera_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_free_camera_test PRIVATE -UNDEBUG)
endif()

add_executable(onyx_trajectory_test EXCLUDE_FROM_ALL tools/trajectory_test.cpp)
target_include_directories(onyx_trajectory_test PRIVATE src include)
target_link_libraries(onyx_trajectory_test PRIVATE onyx_imgui)
if(MSVC)
  target_compile_options(onyx_trajectory_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_trajectory_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_trajectory
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/trajectory-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/TrajectoryTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/trajectory-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" TrajectoryTest
  COMMAND $<TARGET_FILE:onyx_trajectory_test>
  DEPENDS onyx_trajectory_test ${AURA_CLASSES} VERBATIM)

add_executable(onyx_block_overlay_test EXCLUDE_FROM_ALL tools/block_overlay_test.cpp)
target_include_directories(onyx_block_overlay_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_block_overlay_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_block_overlay_test PRIVATE -UNDEBUG)
endif()

add_executable(onyx_weather_test EXCLUDE_FROM_ALL tools/weather_test.cpp)
target_include_directories(onyx_weather_test PRIVATE src include)
target_link_libraries(onyx_weather_test PRIVATE Vulkan::Headers)
if(MSVC)
  target_compile_options(onyx_weather_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_weather_test PRIVATE -UNDEBUG)
endif()



set(NOW_PLAYING_SOURCES src/now_playing/now_playing.cpp src/now_playing/now_playing_win.cpp
  src/now_playing/now_playing_mac.cpp src/now_playing/now_playing_stub.cpp)
set(NOW_PLAYING_HEADERS "")
if(APPLE)
  add_library(onyx_mediaremote SHARED helper/mediaremote_helper.cpp)
  target_compile_options(onyx_mediaremote PRIVATE -fblocks)
  target_link_libraries(onyx_mediaremote PRIVATE "-framework CoreFoundation")
  set_target_properties(onyx_mediaremote PROPERTIES CXX_VISIBILITY_PRESET hidden)
  set(MEDIAREMOTE_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/mediaremote_helper_bytes.hpp)
  add_custom_command(OUTPUT ${MEDIAREMOTE_HEADER}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_class.py
      $<TARGET_FILE:onyx_mediaremote> ${MEDIAREMOTE_HEADER} mediaremote_helper_bytes
    DEPENDS onyx_mediaremote $<TARGET_FILE:onyx_mediaremote> tools/embed_class.py VERBATIM)
  list(APPEND NOW_PLAYING_HEADERS ${MEDIAREMOTE_HEADER})
endif()
add_library(onyx SHARED src/runtime.cpp src/overlay.cpp src/minecraft.cpp src/accounts.cpp src/menu_input.cpp ${NOW_PLAYING_SOURCES} ${NOW_PLAYING_HEADERS} ${MENU_HEADER} ${AURA_HEADER} ${CLIENT_FONT_HEADER} ${CLIENT_BOLD_FONT_HEADER} ${CLIENT_MARK_FONT_HEADER} ${INTRO_LOGO_HEADER} ${ICON_HEADERS} ${POINTER_HEADERS})
target_include_directories(onyx PUBLIC include PRIVATE ${JNI_INCLUDE_DIRS} ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(onyx PRIVATE onyx_menu onyx_jvm_hook onyx_gameplay Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(onyx PUBLIC Vulkan::Headers)
if(WIN32)
  target_link_libraries(onyx PRIVATE runtimeobject windowscodecs shcore ole32)
elseif(APPLE)
  target_link_libraries(onyx PRIVATE "-framework CoreFoundation" "-framework CoreGraphics" "-framework ImageIO")
endif()
target_compile_definitions(onyx PRIVATE ONYX_BUILD)
set_target_properties(onyx PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
if(MSVC)
  target_compile_options(onyx PRIVATE /W4)
else()
  target_compile_options(onyx PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_custom_target(onyx_check_norender
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/norender-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/NoRenderTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/norender-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" NoRenderTest
  DEPENDS ${BRIDGE_CLASS} ${AURA_CLASSES} VERBATIM)


add_custom_target(onyx_check_release
  COMMAND $<TARGET_FILE:onyx_plates_test>
  COMMAND $<TARGET_FILE:onyx_plates_test> --norender
  COMMAND $<TARGET_FILE:onyx_weather_test>
  COMMAND $<TARGET_FILE:onyx_block_overlay_test>
  COMMAND $<TARGET_FILE:onyx_free_camera_test>
  COMMAND $<TARGET_FILE:onyx_hypixel_gui_test>
  DEPENDS onyx_plates_test onyx_weather_test onyx_block_overlay_test
    onyx_free_camera_test onyx_hypixel_gui_test onyx_check_norender
    onyx_check_trajectory onyx_check_aimbot onyx_check_bedbreaker
    onyx_check_labels onyx_check_scaffold_rotation check_projectile
  VERBATIM)

add_custom_target(onyx_check_hand_animation
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge"
    -d ${CMAKE_CURRENT_BINARY_DIR}/hand-animation-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/HandAnimationTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/hand-animation-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge" HandAnimationTest
  DEPENDS ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_hand_animation)

add_executable(onyx_inventory_manager_test EXCLUDE_FROM_ALL tools/inventory_manager_test.cpp)
target_include_directories(onyx_inventory_manager_test PRIVATE src)
target_link_libraries(onyx_inventory_manager_test PRIVATE onyx_scaffold_core)
if(MSVC)
  target_compile_options(onyx_inventory_manager_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_inventory_manager_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_inventory_manager
  COMMAND $<TARGET_FILE:onyx_inventory_manager_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/inventory-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/InventoryManagerTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/inventory-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" InventoryManagerTest
  DEPENDS onyx_inventory_manager_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_inventory_manager)

add_executable(onyx_inventory_ui_test EXCLUDE_FROM_ALL tools/inventory_ui_test.cpp ${CLIENT_FONT_HEADER} ${CLIENT_BOLD_FONT_HEADER})
target_include_directories(onyx_inventory_ui_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(onyx_inventory_ui_test PRIVATE onyx_menu)
if(MSVC)
  target_compile_options(onyx_inventory_ui_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_inventory_ui_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_inventory_ui COMMAND $<TARGET_FILE:onyx_inventory_ui_test> DEPENDS onyx_inventory_ui_test VERBATIM)
add_dependencies(onyx_check_release onyx_check_inventory_ui)



add_executable(onyx_blockesp_test EXCLUDE_FROM_ALL tools/blockesp_test.cpp ${CLIENT_FONT_HEADER} ${CLIENT_BOLD_FONT_HEADER})
target_include_directories(onyx_blockesp_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(onyx_blockesp_test PRIVATE onyx_menu)
if(MSVC)
  target_compile_options(onyx_blockesp_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_blockesp_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_blockesp
  COMMAND $<TARGET_FILE:onyx_blockesp_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/blockesp-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/BlockFinderTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/blockesp-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" BlockFinderTest
  DEPENDS onyx_blockesp_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_blockesp)

add_custom_target(onyx_check_hand_effects
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/hand-effects-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/HandEffectsTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/hand-effects-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" HandEffectsTest
  DEPENDS ${AURA_CLASSES} ${AURA_TRANSFORM_CLASS} VERBATIM)
add_dependencies(onyx_check_release onyx_check_hand_effects)

add_executable(onyx_cheststealer_test EXCLUDE_FROM_ALL tools/cheststealer_test.cpp)
target_include_directories(onyx_cheststealer_test PRIVATE src include ${JNI_INCLUDE_DIRS})
target_link_libraries(onyx_cheststealer_test PRIVATE onyx_gameplay JNI::JVM)
if(MSVC)
  target_compile_options(onyx_cheststealer_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_cheststealer_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_cheststealer
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/cheststealer-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/ChestStealerTest.java ${CMAKE_CURRENT_SOURCE_DIR}/tools/ChestStealerIntegrationTest.java
  COMMAND $<TARGET_FILE:onyx_cheststealer_test> "${CMAKE_CURRENT_BINARY_DIR}/cheststealer-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${BED_RUNTIME_CLASSPATH}"
  DEPENDS ${AURA_CLASSES} onyx_cheststealer_test VERBATIM)
add_dependencies(onyx_check_release onyx_check_cheststealer)

add_custom_target(onyx_check_packetlog
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/packetlog-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/PacketLogTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/packetlog-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" PacketLogTest
  DEPENDS ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_packetlog)

add_executable(onyx_stasis_test EXCLUDE_FROM_ALL tools/stasis_test.cpp)
target_include_directories(onyx_stasis_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_stasis_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_stasis_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_stasis
  COMMAND $<TARGET_FILE:onyx_stasis_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/stasis-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/StasisTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/stasis-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" StasisTest
  DEPENDS onyx_stasis_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_stasis)

add_executable(onyx_nohunger_test EXCLUDE_FROM_ALL tools/nohunger_test.cpp)
target_include_directories(onyx_nohunger_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_nohunger_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_nohunger_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_nohunger
  COMMAND $<TARGET_FILE:onyx_nohunger_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/nohunger-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/NoHungerTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/nohunger-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" NoHungerTest
  DEPENDS onyx_nohunger_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_nohunger)

add_executable(onyx_safewalk_test EXCLUDE_FROM_ALL tools/safewalk_test.cpp)
target_link_libraries(onyx_safewalk_test PRIVATE onyx_scaffold_core)
if(MSVC)
  target_compile_options(onyx_safewalk_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_safewalk_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_safewalk
  COMMAND $<TARGET_FILE:onyx_safewalk_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/safewalk-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/SafeWalkTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/safewalk-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" SafeWalkTest
  DEPENDS onyx_safewalk_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_safewalk)


add_executable(onyx_nofall_test EXCLUDE_FROM_ALL tools/nofall_test.cpp)
target_link_libraries(onyx_nofall_test PRIVATE onyx_scaffold_core)
target_include_directories(onyx_nofall_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_nofall_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_nofall_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_nofall
  COMMAND $<TARGET_FILE:onyx_nofall_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/nofall-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/NoFallTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/nofall-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" NoFallTest
  DEPENDS onyx_nofall_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_nofall)


add_executable(onyx_noslow_test EXCLUDE_FROM_ALL tools/noslow_test.cpp)
target_include_directories(onyx_noslow_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_noslow_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_noslow_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_noslow
  COMMAND $<TARGET_FILE:onyx_noslow_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/noslow-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/NoSlowTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/noslow-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" NoSlowTest
  DEPENDS onyx_noslow_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_noslow)

add_executable(onyx_speed_test EXCLUDE_FROM_ALL tools/speed_test.cpp)
target_include_directories(onyx_speed_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_speed_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_speed_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_speed
  COMMAND $<TARGET_FILE:onyx_speed_test>
  DEPENDS onyx_speed_test VERBATIM)
add_dependencies(onyx_check_release onyx_check_speed)

add_executable(onyx_jumpreset_test EXCLUDE_FROM_ALL tools/jumpreset_test.cpp)
target_include_directories(onyx_jumpreset_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_jumpreset_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_jumpreset_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_jumpreset
  COMMAND $<TARGET_FILE:onyx_jumpreset_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/jumpreset-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/JumpResetTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/jumpreset-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" JumpResetTest
  DEPENDS onyx_jumpreset_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_jumpreset)

add_executable(onyx_velocity_test EXCLUDE_FROM_ALL tools/velocity_test.cpp)
target_include_directories(onyx_velocity_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_velocity_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_velocity_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_velocity
  COMMAND $<TARGET_FILE:onyx_velocity_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/velocity-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/VelocityPacketTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/velocity-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" VelocityPacketTest
  DEPENDS onyx_velocity_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_velocity)

add_executable(onyx_fastmine_test EXCLUDE_FROM_ALL tools/fastmine_test.cpp)
target_include_directories(onyx_fastmine_test PRIVATE src)
if(MSVC)
  target_compile_options(onyx_fastmine_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_fastmine_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_fastmine
  COMMAND $<TARGET_FILE:onyx_fastmine_test>
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -cp "${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}"
    -d ${CMAKE_CURRENT_BINARY_DIR}/fastmine-test ${CMAKE_CURRENT_SOURCE_DIR}/tools/FastMineTest.java
  COMMAND ${Java_JAVA_EXECUTABLE} -cp "${CMAKE_CURRENT_BINARY_DIR}/fastmine-test${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${MINECRAFT_CLASSPATH}" FastMineTest
  DEPENDS onyx_fastmine_test ${AURA_CLASSES} VERBATIM)
add_dependencies(onyx_check_release onyx_check_fastmine)


set(LAG_FIXTURE_DIR ${CMAKE_CURRENT_BINARY_DIR}/lag-fixture)
set(LAG_FIXTURE_CLASS ${LAG_FIXTURE_DIR}/LagFixture.class)
add_custom_command(OUTPUT ${LAG_FIXTURE_CLASS}
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -d ${LAG_FIXTURE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tools/LagFixture.java
  DEPENDS tools/LagFixture.java VERBATIM)
add_custom_target(onyx_lag_fixture DEPENDS ${LAG_FIXTURE_CLASS} ${AURA_CLASSES})
add_executable(onyx_lag_test EXCLUDE_FROM_ALL tools/lag_test.cpp)
target_include_directories(onyx_lag_test PRIVATE include)
target_link_libraries(onyx_lag_test PRIVATE onyx_gameplay JNI::JVM)
add_dependencies(onyx_lag_test onyx_lag_fixture)
if(MSVC)
  target_compile_options(onyx_lag_test PRIVATE /UNDEBUG)
else()
  target_compile_options(onyx_lag_test PRIVATE -UNDEBUG)
endif()
add_custom_target(onyx_check_lag
  COMMAND $<TARGET_FILE:onyx_lag_test> "${LAG_FIXTURE_DIR}${JAVA_PATH_SEPARATOR}${CMAKE_CURRENT_BINARY_DIR}/bridge${JAVA_PATH_SEPARATOR}${BED_RUNTIME_CLASSPATH}"
  DEPENDS onyx_lag_test VERBATIM)
add_dependencies(onyx_check_release onyx_check_lag)
