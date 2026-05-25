cmake_minimum_required(VERSION 3.13)

# Standard Pico SDK boilerplate. Copy pico_sdk_import.cmake from the SDK's
# external/ directory next to this file, or set PICO_SDK_PATH so CMake can
# find it.
include(pico_sdk_import.cmake)

project(pico_ay_test C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(pico_ay_test main.c)

target_link_libraries(pico_ay_test
    pico_stdlib
    hardware_pwm
    hardware_gpio
    hardware_clocks
)

pico_add_extra_outputs(pico_ay_test)
