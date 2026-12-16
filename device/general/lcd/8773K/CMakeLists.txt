# Copyright (c) 2026 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.10)

# Build LCD device drivers for RTL8773K
set(SOURCES "")

if(CONFIG_REALTEK_LCD_SH8601A_454454_MIPI_CMD)
    list(APPEND SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/SH8601A_454454_mipi_cmd.c")
endif()

if(CONFIG_REALTEK_LCD_SH8601A_454454_MIPI_VIDEO)
    list(APPEND SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/SH8601A_454454_mipi_video.c")
endif()

if(CONFIG_REALTEK_LCD_SH8601A_454454_QSPI)
    list(APPEND SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/SH8601A_454454_qspi.c")
endif()

# Add sources and include directory only when any LCD is enabled
if(SOURCES)
    target_sources(${HW_DISPLAY_TARGET_NAME} PRIVATE ${SOURCES})
    target_include_directories(${HW_DISPLAY_TARGET_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
endif()
