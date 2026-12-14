# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 4.5)

# Standard Zephyr package initialization
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(forte_zephyr_app LANGUAGES C CXX)

file(GLOB_RECURSE EXPORTED_FB_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/exported/*.cpp")
target_sources(app PRIVATE src/main.cpp ${EXPORTED_FB_SOURCES})
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/exported")

if(CONFIG_BOARD_TEENSY41)
  target_sources(app PRIVATE boards/teensy41_reboot.c)
endif()

if(CONFIG_SOC_SERIES_ESP32 AND CONFIG_ESP32_REGION_1_NOINIT)
  zephyr_linker_sources(SECTIONS boards/wt32_eth01_dram1.ld)
  target_sources(app PRIVATE boards/esp32_dram1_heap.c)
  zephyr_ld_options(
    -Wl,--wrap=malloc
    -Wl,--wrap=calloc
    -Wl,--wrap=realloc
    -Wl,--wrap=free
  )
endif()

include(ExternalProject)

set(FORTE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/org.eclipse.4diac.forte")
set(FORTE_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/forte-build")
set(FORTE_MAIN_LIB "${FORTE_BINARY_DIR}/libforte.a")
set(FORTE_LD_FILE "${CMAKE_CURRENT_BINARY_DIR}/forte_libs.ld")
set(FORTE_COLLECT_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/collect_forte_libs.cmake")

# Auto-detect ccache if available on PATH
find_program(CCACHE_PROGRAM ccache)
set(FORTE_CCACHE_CACHE_ENTRIES "")
if(CCACHE_PROGRAM)
    message(STATUS "Auto-detected ccache for forte_external: ${CCACHE_PROGRAM}")
    set(FORTE_CCACHE_CACHE_ENTRIES "
set(CMAKE_C_COMPILER_LAUNCHER [==[${CCACHE_PROGRAM}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_CXX_COMPILER_LAUNCHER [==[${CCACHE_PROGRAM}]==] CACHE FILEPATH \"\" FORCE)
")
endif()

# 1. Extract Zephyr's flags (this strips single-arg $<TARGET_PROPERTY:prop> expressions)
zephyr_get_include_directories_for_lang_as_string(C ZEPHYR_C_INCLUDES)
zephyr_get_include_directories_for_lang_as_string(CXX ZEPHYR_CXX_INCLUDES)

zephyr_get_compile_definitions_for_lang_as_string(C ZEPHYR_C_DEFINES)
zephyr_get_compile_definitions_for_lang_as_string(CXX ZEPHYR_CXX_DEFINES)

zephyr_get_compile_options_for_lang_as_string(C ZEPHYR_C_OPTIONS)
zephyr_get_compile_options_for_lang_as_string(CXX ZEPHYR_CXX_OPTIONS)

set(RAW_C_FLAGS "${CMAKE_C_FLAGS} ${ZEPHYR_C_OPTIONS} ${ZEPHYR_C_DEFINES} ${ZEPHYR_C_INCLUDES}")
set(RAW_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${ZEPHYR_CXX_OPTIONS} ${ZEPHYR_CXX_DEFINES} ${ZEPHYR_CXX_INCLUDES}")

# 2. Use file(GENERATE) to evaluate the remaining $<JOIN:...> and $<TARGET_PROPERTY:compiler,...> expressions
set(FORTE_CACHE_FILE "${CMAKE_CURRENT_BINARY_DIR}/forte_initial_cache.cmake")

file(GENERATE OUTPUT "${FORTE_CACHE_FILE}" CONTENT "
set(CMAKE_SYSTEM_NAME Generic CACHE STRING \"\" FORCE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY CACHE STRING \"\" FORCE)
set(CMAKE_C_COMPILER [==[${CMAKE_C_COMPILER}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_CXX_COMPILER [==[${CMAKE_CXX_COMPILER}]==] CACHE FILEPATH \"\" FORCE)
${FORTE_CCACHE_CACHE_ENTRIES}
set(CMAKE_AR [==[${CMAKE_AR}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_RANLIB [==[${CMAKE_RANLIB}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_C_FLAGS [==[${RAW_C_FLAGS}]==] CACHE STRING \"\" FORCE)
set(CMAKE_CXX_FLAGS [==[${RAW_CXX_FLAGS}]==] CACHE STRING \"\" FORCE)

# Required by 4diac FORTE for static library linking
set(CMAKE_LINK_LIBRARY_USING_WHOLE_ARCHIVE \"LINKER:--whole-archive\" \"<LINK_ITEM>\" \"LINKER:--no-whole-archive\" CACHE STRING \"\" FORCE)
set(CMAKE_LINK_LIBRARY_USING_WHOLE_ARCHIVE_SUPPORTED TRUE CACHE BOOL \"\" FORCE)
set(CMAKE_LINK_LIBRARY_WHOLE_ARCHIVE_ATTRIBUTES LIBRARY_TYPE=STATIC DEDUPLICATION=YES OVERRIDE=DEFAULT CACHE STRING \"\" FORCE)
")

# 3. Generate a build-time helper script that globs all compiled *.a files
#    and writes a GNU linker script fragment (forte_libs.ld)
file(WRITE "${FORTE_COLLECT_SCRIPT}" "
file(GLOB_RECURSE ALL_FORTE_ARCHIVES \"${FORTE_BINARY_DIR}/*.a\")
list(FILTER ALL_FORTE_ARCHIVES EXCLUDE REGEX \"CMakeFiles/\")
set(LD_CONTENT \"INPUT(\\n\")
foreach(archive IN LISTS ALL_FORTE_ARCHIVES)
    string(APPEND LD_CONTENT \"  \\\"\${archive}\\\"\\n\")
endforeach()
string(APPEND LD_CONTENT \")\\n\")
file(WRITE \"${FORTE_LD_FILE}\" \"\${LD_CONTENT}\")
file(TOUCH \"${FORTE_LD_FILE}\")
")

# Optional override for the generated IEC 61499 I/O FB type name (defaults to ZephyrIO_<BOARD>)
set(FORTE_ZEPHYR_IO_FB_NAME "" CACHE STRING "Override generated IEC 61499 I/O FB type name")

# 4. Build FORTE and collect all generated .a archives right after compilation
ExternalProject_Add(forte_external
    DEPENDS zephyr_generated_headers
    SOURCE_DIR "${FORTE_SOURCE_DIR}"
    BINARY_DIR "${FORTE_BINARY_DIR}"
    BUILD_ALWAYS 1
    CMAKE_ARGS
        -G "Ninja"
        -C "${FORTE_CACHE_FILE}"
        # FORTE Zephyr Architecture & Library Settings
        -DFORTE_ARCHITECTURE=Zephyr
        -DFORTE_BUILD_EXECUTABLE=OFF
        -DFORTE_TESTS=OFF
        -DFORTE_LOGLEVEL=LOGWARNING
        -DFORTE_SUPPORT_BOOT_FILE=ON
        -DFORTE_BOOT_FILE_LOCATION=/lfs1/forte.fboot
        -DFORTE_COM_ETH=ON
        # Function Block Modules
        -DFORTE_MODULE_CONVERT=OFF
        -DFORTE_MODULE_IEC61131=ON
        -DFORTE_MODULE_ZEPHYR=ON
        -DFORTE_MODULE_WDT=ON
        -DFORTE_ZEPHYR_BASE=${ZEPHYR_BASE}
        -DFORTE_ZEPHYR_EDT_PICKLE=${CMAKE_BINARY_DIR}/zephyr/edt.pickle
        -DFORTE_ZEPHYR_BOARD=${BOARD}
        "-DFORTE_ZEPHYR_FBT_OUTPUT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/Type Library"
        "-DFORTE_ZEPHYR_IO_FB_NAME=${FORTE_ZEPHYR_IO_FB_NAME}"
        -DFORTE_IO=ON
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR>
          COMMAND ${CMAKE_COMMAND} -P "${FORTE_COLLECT_SCRIPT}"
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${FORTE_MAIN_LIB}" "${FORTE_LD_FILE}"
)

# Ensure forte_external finishes building and generating forte_libs.ld before 'app' links
add_dependencies(app forte_external)

# Include FORTE source and generated headers for main.cpp
target_include_directories(app PRIVATE
    "${FORTE_SOURCE_DIR}/core/include"
    "${FORTE_SOURCE_DIR}/core/arch/common/include"
    "${FORTE_SOURCE_DIR}/core/arch/zephyr/include"
    "${FORTE_BINARY_DIR}/core/include"
    "${FORTE_BINARY_DIR}/include"
    "${FORTE_BINARY_DIR}/core/src_gen"
)

# Pass the generated linker script fragment inside an atomic --whole-archive group
target_link_libraries(app PRIVATE
    "-Wl,--whole-archive,${FORTE_LD_FILE},--no-whole-archive"
)
set_property(GLOBAL APPEND PROPERTY ZEPHYR_FINAL_LINK_DEPENDS "${FORTE_LD_FILE}")
foreach(zephyr_exe IN ITEMS zephyr_pre0 zephyr_final)
    if(TARGET ${zephyr_exe})
        set_property(TARGET ${zephyr_exe} APPEND PROPERTY LINK_DEPENDS "${FORTE_LD_FILE}")
    endif()
endforeach()

# 5. Pack lfs_root/ into a LittleFS image matching lfs_partition or storage_partition in devicetree
find_program(MKLITTLEFS_EXE mklittlefs)
execute_process(
    COMMAND "${PYTHON_EXECUTABLE}" -c "import littlefs"
    RESULT_VARIABLE PYTHON_LITTLEFS_RESULT
    OUTPUT_QUIET
    ERROR_QUIET
)

set(LFS_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lfs_root")
set(LFS_BIN_FILE "${CMAKE_CURRENT_BINARY_DIR}/littlefs.bin")
set(LFS_PACK_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/scripts/pack_littlefs.py")
set(LFS_PACKER_AVAILABLE FALSE)
if(MKLITTLEFS_EXE OR PYTHON_LITTLEFS_RESULT EQUAL 0)
    set(LFS_PACKER_AVAILABLE TRUE)
endif()

dt_nodelabel(STORAGE_PART_NODE NODELABEL "lfs_partition")
if(NOT STORAGE_PART_NODE)
    dt_nodelabel(STORAGE_PART_NODE NODELABEL "storage_partition")
endif()
if(STORAGE_PART_NODE)
    dt_reg_addr(STORAGE_PART_ADDR PATH "${STORAGE_PART_NODE}")
    dt_reg_size(STORAGE_PART_SIZE PATH "${STORAGE_PART_NODE}")
endif()

if(LFS_PACKER_AVAILABLE AND EXISTS "${LFS_ROOT_DIR}" AND STORAGE_PART_SIZE)
    file(GLOB_RECURSE LFS_ROOT_FILES CONFIGURE_DEPENDS "${LFS_ROOT_DIR}/*")
    if(MKLITTLEFS_EXE)
        add_custom_command(
            OUTPUT "${LFS_BIN_FILE}"
            COMMAND "${MKLITTLEFS_EXE}" -c "${LFS_ROOT_DIR}" -b 4096 -p 16 -s ${STORAGE_PART_SIZE} "${LFS_BIN_FILE}"
            DEPENDS ${LFS_ROOT_FILES}
            COMMENT "Packing ${LFS_ROOT_DIR} into LittleFS image (${LFS_BIN_FILE}) via mklittlefs for offset ${STORAGE_PART_ADDR}"
        )
    else()
        add_custom_command(
            OUTPUT "${LFS_BIN_FILE}"
            COMMAND "${PYTHON_EXECUTABLE}" "${LFS_PACK_SCRIPT}" "${LFS_ROOT_DIR}" "${LFS_BIN_FILE}" "${STORAGE_PART_SIZE}"
            DEPENDS ${LFS_ROOT_FILES} "${LFS_PACK_SCRIPT}"
            COMMENT "Packing ${LFS_ROOT_DIR} into LittleFS image (${LFS_BIN_FILE}) via littlefs-python for offset ${STORAGE_PART_ADDR}"
        )
    endif()
    add_custom_target(littlefs_image ALL DEPENDS "${LFS_BIN_FILE}")

    if("${BOARD}" STREQUAL "teensy41" AND STORAGE_PART_ADDR)
        set(MERGED_HEX_FILE "${CMAKE_CURRENT_BINARY_DIR}/zephyr/zephyr_with_lfs.hex")
        dt_reg_addr(FLASH_BASE_ADDR PATH "/soc/spi@402a8000/flash@0")
        if(NOT FLASH_BASE_ADDR)
            set(FLASH_BASE_ADDR 0x60000000)
        endif()
        add_custom_command(
            OUTPUT "${MERGED_HEX_FILE}"
            COMMAND "${PYTHON_EXECUTABLE}" -c
                "import sys; from intelhex import IntelHex; ih=IntelHex(sys.argv[1]); lfs=IntelHex(); lfs.loadbin(sys.argv[2], offset=int(sys.argv[3],0)+int(sys.argv[4],0)); ih.merge(lfs, overlap='replace'); ih.write_hex_file(sys.argv[5])"
                "${CMAKE_CURRENT_BINARY_DIR}/zephyr/zephyr.hex"
                "${LFS_BIN_FILE}"
                "${FLASH_BASE_ADDR}"
                "${STORAGE_PART_ADDR}"
                "${MERGED_HEX_FILE}"
            DEPENDS zephyr_final "${LFS_BIN_FILE}"
            COMMENT "Merging ${LFS_BIN_FILE} into ${MERGED_HEX_FILE} for Teensy 4.1"
        )
        add_custom_target(teensy_merged_hex ALL DEPENDS "${MERGED_HEX_FILE}")
        board_finalize_runner_args(teensy "--hex-file=${MERGED_HEX_FILE}")
    endif()
elseif(EXISTS "${LFS_ROOT_DIR}" AND NOT LFS_PACKER_AVAILABLE)
    message(WARNING "Neither mklittlefs nor Python littlefs module found; skipping ${LFS_BIN_FILE} generation")
endif()
