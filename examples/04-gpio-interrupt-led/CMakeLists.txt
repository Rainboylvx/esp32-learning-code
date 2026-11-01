# ESP-IDF 工程根 CMakeLists.txt：只负责引入 IDF 构建系统并声明工程名。
cmake_minimum_required(VERSION 3.16)

# IDF_PATH 由环境变量提供，需先用 activate 脚本激活 ESP-IDF 环境。
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(04-gpio-interrupt-led)
