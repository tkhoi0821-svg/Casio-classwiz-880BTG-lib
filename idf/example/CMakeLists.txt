cmake_minimum_required(VERSION 3.16)
# the library (this folder's parent's parent) is a component
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(casio_example)
