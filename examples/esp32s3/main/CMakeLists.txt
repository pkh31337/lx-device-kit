# SPDX-License-Identifier: Apache-2.0
set(KIT "${CMAKE_CURRENT_LIST_DIR}/../../..")
set(CORE "${KIT}/core")
set(DEMO "${KIT}/examples/tone")
set(ASSET "${KIT}/vectors/ten-seconds.opus")
if(DEFINED LX_SAMPLE)
    set(ASSET "${LX_SAMPLE}")
endif()
if(NOT "$ENV{LX_ARDUINO}" STREQUAL "")
    set(EXTRA_SRC "${KIT}/examples/arduino/starter.cpp")
    set(EXTRA_REQ arduino)
endif()
set(DEVICE_SOURCE "${DEMO}/tone.c")
if(LX_PROVIDER)
    set(DEVICE_SOURCE "${LX_PROVIDER}/source.c")
    set(FILE_ONLY --files-only)
endif()
idf_component_register(
    SRCS "radio.c" "starter.c" "local.c" "${CORE}/lx_device.c" "${CORE}/lx_secure.c" "${DEVICE_SOURCE}" ${EXTRA_SRC}
    INCLUDE_DIRS "." "${CORE}/include" "${DEMO}"
    PRIV_REQUIRES bootloader_support bt nvs_flash mbedtls esp_timer esp_driver_uart esp_driver_gpio esp_driver_rmt esp_driver_i2s esp_psram ${EXTRA_REQ})
if(NOT "$ENV{LX_ARDUINO}" STREQUAL "")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_ARDUINO_HOST=1)
endif()
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(LX_PROVIDER)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_CUSTOM_PROVIDER=1)
    target_compile_options(${COMPONENT_LIB} PRIVATE "-ffile-prefix-map=${LX_PROVIDER}=/LX_PROVIDER")
    target_include_directories(${COMPONENT_LIB} PRIVATE "${LX_PROVIDER}")
endif()
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/sample.inc"
    COMMAND ${PYTHON} -B "${KIT}/tools/fixture.py" "${CMAKE_CURRENT_BINARY_DIR}/sample.inc" "${ASSET}" ${FILE_ONLY}
    DEPENDS "${KIT}/tools/fixture.py" "${ASSET}" "${KIT}/vectors/ten-seconds.opus" VERBATIM)
set_source_files_properties("${DEVICE_SOURCE}" PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/sample.inc")
