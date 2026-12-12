# Build thử giao diện trên PC (không cần ESP32):
#   mkdir build && cd build
#   cmake -DLGFX_DIR=/đường/dẫn/LovyanGFX ..   # thư mục có src/ của LovyanGFX
#   make && ./preview .
cmake_minimum_required(VERSION 3.8)
project(ui_preview CXX C)
set(LGFX_DIR "" CACHE PATH "Thư mục gốc của LovyanGFX")
add_definitions(-DLGFX_SDL)
file(GLOB LGFX_SRC CONFIGURE_DEPENDS
  ${LGFX_DIR}/src/lgfx/Fonts/efont/*.c
  ${LGFX_DIR}/src/lgfx/Fonts/IPA/*.c
  ${LGFX_DIR}/src/lgfx/Fonts/lvgl/*.c
  ${LGFX_DIR}/src/lgfx/utility/*.c
  ${LGFX_DIR}/src/lgfx/v1/*.cpp
  ${LGFX_DIR}/src/lgfx/v1/panel/*.cpp
  ${LGFX_DIR}/src/lgfx/v1/touch/*.cpp
  ${LGFX_DIR}/src/lgfx/v1/lv_font/*.c)
add_executable(preview preview.cpp ${LGFX_SRC})
target_include_directories(preview PUBLIC ${LGFX_DIR}/src)
find_package(SDL2 REQUIRED)
include_directories(${SDL2_INCLUDE_DIRS})
target_link_libraries(preview -lpthread ${SDL2_LIBRARIES})
target_compile_features(preview PUBLIC cxx_std_17)
