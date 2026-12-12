cmake_minimum_required(VERSION 3.22)

list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../shared/sensor_status_ui")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(ctrl_thermostat_core)
