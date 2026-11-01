# ESP-IDF 工程入口：必须先加载 IDF，再声明项目。
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(lesson_23_internal_temperature)
