# Copyright (c) 2024 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.10)

# SOC series to chip directory mapping
set(SOC_CHIP_PAIRS
    "CONFIG_SOC_SERIES_RTL8773K|8773K"
)

# Build list of chip directories that match the current SOC
set(ACTIVE_CHIP_DIRS "")
foreach(pair IN LISTS SOC_CHIP_PAIRS)
    string(REPLACE "|" ";" pair_list "${pair}")
    list(GET pair_list 0 soc_config)
    list(GET pair_list 1 chip_dir)
    if(${soc_config})
        list(APPEND ACTIVE_CHIP_DIRS ${chip_dir})
    endif()
endforeach()

# LCD type config to chip directory mapping (general drivers only)
set(LCD_CONFIG_CHIP_PAIRS
    "CONFIG_REALTEK_LCD_SH8601A_454454_MIPI_CMD|8773K"
    "CONFIG_REALTEK_LCD_SH8601A_454454_MIPI_VIDEO|8773K"
    "CONFIG_REALTEK_LCD_SH8601A_454454_QSPI|8773K"
)

# Process LCD configs to add chip subdirectories.
# Multiple LCD configs may map to the same chip_dir (e.g. SH8601Z and ST77916 both -> 8773G);
# track already-added dirs to avoid CMake duplicate-binary-directory errors.
set(LCD_ADDED_CHIP_DIRS "")
foreach(pair IN LISTS LCD_CONFIG_CHIP_PAIRS)
    string(REPLACE "|" ";" pair_list "${pair}")
    list(GET pair_list 0 lcd_config)
    list(GET pair_list 1 chip_dir)
    if(${lcd_config} AND (chip_dir IN_LIST ACTIVE_CHIP_DIRS) AND NOT (chip_dir IN_LIST LCD_ADDED_CHIP_DIRS))
        set(sub_path "${CMAKE_CURRENT_SOURCE_DIR}/lcd/${chip_dir}")
        if(EXISTS "${sub_path}/CMakeLists.txt")
            add_subdirectory("lcd/${chip_dir}")
            list(APPEND LCD_ADDED_CHIP_DIRS ${chip_dir})
        endif()
    endif()
endforeach()
