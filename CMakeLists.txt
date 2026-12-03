cmake_minimum_required(VERSION 3.12)

set(NAME wax-watch)

# Where the SDKs live on this PC (override with -DPICO_SDK_PATH=... etc.)
if(NOT DEFINED PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH C:/VSARM/pico-sdk)
endif()
if(NOT DEFINED PIMORONI_PICO_PATH AND NOT DEFINED ENV{PIMORONI_PICO_PATH})
    set(PIMORONI_PICO_PATH C:/VSARM/pimoroni-pico)
endif()
set(PICO_BOARD pico_w)
include(pimoroni_pico_import.cmake)
include(pico_sdk_import.cmake)

# Gooey boilerplate
project(${NAME} C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Initialize the SDK
pico_sdk_init()

# Add your source files
add_executable(${NAME}
    src/main.cpp
    src/app.cpp
    src/batch.cpp
    src/buttons.cpp
    src/heater.cpp
    src/link.cpp
    src/logo.cpp
    src/menu.cpp
    src/palette.cpp
    src/settings.cpp
    src/settings_values.cpp
    src/splash.cpp
    src/temperature.cpp
    src/ui.cpp
    src/crc.cpp
)
target_include_directories(${NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/src)

# Include required libraries
include(common/pimoroni_i2c)
include(common/pimoroni_bus)
include(libraries/bitmap_fonts/bitmap_fonts)
include(libraries/hershey_fonts/hershey_fonts)
include(drivers/st7789/st7789)
include(libraries/pico_graphics/pico_graphics)
include(drivers/rgbled/rgbled)
include(drivers/button/button)
include(libraries/pico_display_2/pico_display_2)

add_subdirectory(modules/pico-onewire)

# Pull in pico libraries that we need
target_link_libraries(${NAME}   pico_stdlib
                                hardware_flash
                                hardware_watchdog
                                hardware_spi
                                hardware_pwm
                                hardware_dma
                                rgbled
                                button
                                pico_display_2
                                st7789
                                pico_graphics
                                pico_one_wire
                                pico_cyw43_arch_lwip_poll)
target_compile_definitions(${NAME} PRIVATE CYW43_HOST_NAME=\"WaxWatch\")

# Set up files for the release packages
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/${NAME}.uf2
    ${CMAKE_CURRENT_LIST_DIR}/README.md
    DESTINATION .
)

set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_GENERATOR "ZIP" "TGZ")
include(CPack)

# Enable USB printf
pico_enable_stdio_usb(${NAME} 1)
pico_enable_stdio_uart(${NAME} 0)

# create map/bin/hex file etc.
pico_add_extra_outputs(${NAME})