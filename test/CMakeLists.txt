Include(FetchContent)

FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG v3.8.1
)

FetchContent_MakeAvailable(Catch2)

add_executable(tests
    button.cpp
    slider.cpp
    expressions.cpp
    text_input_cursor.cpp
    text_input_autofocus.cpp
    key_mappings.cpp
    xml.cpp
    image.cpp
    draw_line.cpp
    compositor.cpp
    opacity.cpp
    switch_animation.cpp
    progress_bar.cpp
    image_animation.cpp
    js_engine.cpp
    pointer_events.cpp
    linux_desktop.cpp
    component_order.cpp
    timers.cpp
    palette.cpp
    font.cpp
    shadow.cpp
    ripple.cpp
    border.cpp
    move.cpp
    blocks_touch.cpp
    drag.cpp
    slider_wheel.cpp
    font_property.cpp
    view_long_press.cpp
    release_drawings.cpp
    division_background.cpp
    keyboard_key.cpp
)

target_link_libraries(tests PRIVATE grvl Catch2::Catch2WithMain)

target_compile_definitions(tests PRIVATE
    "GRVL_TEST_TTF=\"${CMAKE_CURRENT_SOURCE_DIR}/../samples/greeter/romfs/fonts/inter-regular.ttf\""
    "GRVL_TEST_FONT=\"${CMAKE_CURRENT_SOURCE_DIR}/../samples/empty/romfs/fonts/mona16.gbf\"")
