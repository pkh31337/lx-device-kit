# SPDX-License-Identifier: Apache-2.0
# Use a fixed metadata window, separate from file buffers. Other targets
# retain normal FatFs operations. Include after idf_component_register.
if(CONFIG_SPIRAM AND CONFIG_FATFS_PER_FILE_CACHE AND NOT CONFIG_FATFS_USE_DYN_BUFFERS
   AND IDF_VERSION_MAJOR EQUAL 5 AND IDF_VERSION_MINOR EQUAL 5)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LX_FAT_CACHE=1)
    target_sources(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/lx_fat_cache.c")
    target_link_options(${COMPONENT_LIB} INTERFACE
        "-Wl,--wrap=ff_disk_read" "-Wl,--wrap=ff_disk_write" "-Wl,--wrap=ff_disk_ioctl")
endif()
