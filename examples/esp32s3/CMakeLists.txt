# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32s3)
set(PROJECT_VER "0.1.0-dev.1")
set(COMPONENTS main)
# IDF resolves early component requirements in a separate CMake process.
set(ENV{LX_ARDUINO} "${LX_ARDUINO}")
if(LX_ARDUINO)
    list(APPEND COMPONENTS arduino)
    set(EXTRA_COMPONENT_DIRS "${LX_ARDUINO}")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(lx_starter)

# IDF remaps its project and build tree. Portable sources are outside both.
# Apply narrow maps so an out/ below the kit and an external --out agree.
get_filename_component(KIT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." REALPATH)
idf_component_get_property(starter_lib main COMPONENT_LIB)
target_compile_options(${starter_lib} PRIVATE
    "-ffile-prefix-map=${KIT_ROOT}/core=/LX_KIT/core"
    "-ffile-prefix-map=${KIT_ROOT}/examples/tone=/LX_KIT/examples/tone"
    "-ffile-prefix-map=${KIT_ROOT}/examples/arduino=/LX_KIT/examples/arduino")
if(LX_ARDUINO)
    idf_component_get_property(arduino_lib arduino COMPONENT_LIB)
    foreach(lib ${arduino_lib} ${starter_lib})
        target_compile_options(${lib} PRIVATE "-ffile-prefix-map=${LX_ARDUINO}=/ARDUINO_CORE")
    endforeach()
endif()
