# SPDX-License-Identifier: Apache-2.0
set(KIT "${CMAKE_CURRENT_LIST_DIR}/../../..")
set(TONE "${KIT}/examples/tone")
set(ASSET "${KIT}/vectors/ten-seconds.opus")
if(NOT "$ENV{LX_ARDUINO}" STREQUAL "")
    set(EXTRA_SRC "${KIT}/examples/arduino/starter.cpp")
    set(EXTRA_REQ arduino)
endif()
set(DEVICE_SOURCE "${TONE}/tone.c")
if(LX_PROVIDER)
    set(DEVICE_SOURCE "${LX_PROVIDER}/source.c")
    set(ASSET "${LX_PROVIDER}/sample.opus")
    set(FILE_ONLY --files-only)
endif()
if(NOT "$ENV{LX_CODEC}" STREQUAL "")
    list(APPEND EXTRA_SRC "studio.c" "${KIT}/lx_live.c" "${KIT}/recorder/ogg_opus.c")
    list(APPEND EXTRA_REQ esp_audio_codec esp_driver_spi sdmmc fatfs)
endif()
idf_component_register(
    SRCS "starter.c" "local.c" "${KIT}/lx_device.c" "${KIT}/lx_secure.c" "${KIT}/lx_access.c"
         "${KIT}/lx_wire.c" "${KIT}/esp/lx_pair.c" "${KIT}/esp/lx_radio.c"
         "${DEVICE_SOURCE}" ${EXTRA_SRC}
    INCLUDE_DIRS "." "${KIT}/recorder" "${KIT}/include" "${KIT}/esp" "${TONE}"
    PRIV_REQUIRES bootloader_support bt nvs_flash mbedtls esp_timer esp_driver_gpio esp_driver_rmt esp_driver_i2s
        esp_driver_usb_serial_jtag esp_psram ${EXTRA_REQ})
if(NOT CONFIG_BT_NIMBLE_ENABLED OR NOT CONFIG_MBEDTLS_SSL_PROTO_TLS1_3 OR
   NOT CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE OR CONFIG_BT_NIMBLE_NVS_PERSIST)
    message(FATAL_ERROR "Review BLE and TLS settings")
endif()
if(LX_CODEC)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_VOICE_EXAMPLE=1)
endif()
if(CONFIG_LX_USB_EXERCISE)
    if(CONFIG_LX_BUTTON OR CONFIG_LX_PDM OR CONFIG_LX_INMP441 OR CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE
       OR NOT CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG OR LX_ARDUINO)
        message(FATAL_ERROR "USB exercise cannot use a microphone, GPIO, Arduino or disk")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_EPHEMERAL_EXAMPLE=1)
endif()
if(LX_ARDUINO)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_ARDUINO_HOST=1)
endif()
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(LX_PROVIDER)
    if(CONFIG_LX_PDM OR CONFIG_LX_INMP441 OR CONFIG_LX_LIVE)
        message(FATAL_ERROR "Start with a read-only provider")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_CUSTOM_PROVIDER=1)
    target_compile_options(${COMPONENT_LIB} PRIVATE "-ffile-prefix-map=${LX_PROVIDER}=/LX_PROVIDER")
    target_include_directories(${COMPONENT_LIB} PRIVATE "${LX_PROVIDER}")
endif()
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/sample.inc"
    COMMAND ${PYTHON} -B "${KIT}/scripts/fixture.py" "${CMAKE_CURRENT_BINARY_DIR}/sample.inc" "${ASSET}" ${FILE_ONLY}
    DEPENDS "${KIT}/scripts/fixture.py" "${ASSET}" "${KIT}/vectors/ten-seconds.opus" VERBATIM)
set_source_files_properties("${DEVICE_SOURCE}" PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/sample.inc")
