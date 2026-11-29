cmake_minimum_required(VERSION 3.22)

include(${CMAKE_CURRENT_LIST_DIR}/cmake/version.cmake)

# Hardware drivers live in devices/, one component per device.
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/devices)

# The board: `idf.py -DAUTH_BOARD=sticky build` (x4pro, sticky, dev; default
# x4pro). Kept in the build directory's cache: one directory per board.
set(AUTH_BOARD "x4pro" CACHE STRING "Board the firmware is built for: x4pro, sticky, dev")
set(_auth_board_ids x4pro kX4Pro sticky kSticky dev kDev)
list(FIND _auth_board_ids "${AUTH_BOARD}" _auth_board_index)
if(_auth_board_index LESS 0 OR AUTH_BOARD MATCHES "^k")
    message(FATAL_ERROR "AUTH_BOARD=${AUTH_BOARD}: not x4pro, sticky or dev")
endif()
math(EXPR _auth_board_index "${_auth_board_index} + 1")
list(GET _auth_board_ids ${_auth_board_index} AUTH_BOARD_ID)
message(STATUS "Board: ${AUTH_BOARD} (${AUTH_BOARD_ID})")
# A board's own settings on top of sdkconfig.defaults (the Sticky: console on
# UART0), its sdkconfig in the build directory: the X4 Pro's stays untouched.
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.${AUTH_BOARD}")
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
    set(SDKCONFIG_DEFAULTS
        "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.${AUTH_BOARD}")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# devices/config.h turns it into boards::kBoardId.
idf_build_set_property(COMPILE_DEFINITIONS "AUTH_BOARD_ID=${AUTH_BOARD_ID}" APPEND)
project(esp32-authenticator)
