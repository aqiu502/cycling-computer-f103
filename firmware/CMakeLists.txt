cmake_minimum_required(VERSION 3.23)
project(CyclingComputerF103 LANGUAGES C ASM)


# 使用 C99，并导出 VS Code 代码提示需要的编译信息
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# STM32F103C8T6 使用 Cortex-M3 内核和 Thumb 指令
set(CPU_FLAGS
    -mcpu=cortex-m3
    -mthumb
)

# 定义所有固件目标共用的编译选项
set(COMMON_COMPILE_FLAGS
    ${CPU_FLAGS}
    -Wall
    -ffunction-sections
    -fdata-sections
)

# 标明芯片型号，并启用标准外设库接口
set(COMMON_COMPILE_DEFINITIONS
    STM32F10X_MD
    USE_STDPERIPH_DRIVER
)

# 定义所有固件目标共用的链接选项
set(COMMON_LINK_FLAGS
    ${CPU_FLAGS}
    -Wl,--gc-sections
)

# 当前工程配置文件所在的 firmware 目录
set(FIRMWARE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

# STM32F103 平台文件目录
set(PLATFORM_DIR "${FIRMWARE_DIR}/Platform/STM32F103")

# 两个固件目标共用的头文件搜索目录
set(COMMON_INCLUDE_DIRS
    "${PLATFORM_DIR}"
    "${PLATFORM_DIR}/Start"
    "${PLATFORM_DIR}/Library"
)

# 两个目标都需要启动文件、芯片系统初始化和 Cortex-M3 内核支持
set(STARTUP_SOURCES
    "${PLATFORM_DIR}/Start/startup_stm32f10x_md.s"
    "${PLATFORM_DIR}/Start/system_stm32f10x.c"
    "${PLATFORM_DIR}/Start/core_cm3.c"
)

# 创建一个固件目标：传入目标名、main 文件、链接脚本和目标专属头文件目录
function(add_firmware_image target main_source linker_script)
    # 把启动文件和该目标自己的 main 一起编译
    add_executable(${target}
        ${STARTUP_SOURCES}
        "${main_source}"
    )

    # 给该目标配置共用目录和调用时传入的专属目录
    target_include_directories(${target} PRIVATE
        ${COMMON_INCLUDE_DIRS}
        ${ARGN}
    )

    # 给编译器传入芯片型号和标准外设库宏
    target_compile_definitions(${target} PRIVATE
        ${COMMON_COMPILE_DEFINITIONS}
    )

    # 配置通用选项，以及 Debug 和 Release 各自的优化设置
    target_compile_options(${target} PRIVATE
        ${COMMON_COMPILE_FLAGS}
        $<$<CONFIG:Debug>:-O0>
        $<$<CONFIG:Debug>:-g3>
        $<$<CONFIG:Debug>:-ggdb>
        $<$<CONFIG:Release>:-Os>
    )

    # 计算这个目标自己的链接脚本路径
    set(linker_script_path "${FIRMWARE_DIR}/${linker_script}")

    # 让链接器按目标专属脚本放置程序，并生成独立 map 文件
    target_link_options(${target} PRIVATE
        ${COMMON_LINK_FLAGS}
        "-T${linker_script_path}"
        "--specs=nano.specs"
        "--specs=nosys.specs"
        "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${target}.map"
        "-Wl,--print-memory-usage"
    )

    # 链接脚本变化时，要求重新链接；固件文件使用 .elf 后缀
    set_target_properties(${target} PROPERTIES
        SUFFIX ".elf"
        LINK_DEPENDS "${linker_script_path}"
    )

    # 链接成功后，输出大小统计，并生成 HEX 和 BIN 文件
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_SIZE}" "$<TARGET_FILE:${target}>"
        COMMAND "${CMAKE_OBJCOPY}" -O ihex
        "$<TARGET_FILE:${target}>"
        "${CMAKE_CURRENT_BINARY_DIR}/${target}.hex"
        COMMAND "${CMAKE_OBJCOPY}" -O binary
        "$<TARGET_FILE:${target}>"
        "${CMAKE_CURRENT_BINARY_DIR}/${target}.bin"
        VERBATIM
    )
endfunction()

# 引导程序使用自己的入口、头文件目录和 16 KiB 链接脚本
add_firmware_image(
    cycling_boot
    "${FIRMWARE_DIR}/Bootloader/main.c"
    "Platform/STM32F103/Linker/cycling_boot.ld"
    "${FIRMWARE_DIR}/Bootloader"
)

# 应用程序使用自己的入口、头文件目录和 48 KiB 链接脚本
add_firmware_image(
    cycling_app
    "${FIRMWARE_DIR}/App/main.c"
    "Platform/STM32F103/Linker/cycling_app.ld"
    "${FIRMWARE_DIR}/App"
    "${FIRMWARE_DIR}/Business"
)

# 轮速换算属于应用业务，仅加入 App 目标。
target_sources(cycling_app PRIVATE
    "${FIRMWARE_DIR}/Business/wheel_meter.c"
    "${FIRMWARE_DIR}/Business/cadence_meter.c"
    "${PLATFORM_DIR}/timebase.c"
    "${PLATFORM_DIR}/pulse_capture.c"
    "${PLATFORM_DIR}/Library/stm32f10x_gpio.c"
    "${PLATFORM_DIR}/Library/stm32f10x_rcc.c"
    "${PLATFORM_DIR}/Library/stm32f10x_tim.c"
    "${PLATFORM_DIR}/Library/misc.c" # NVIC 等内核外设配置
)
# 应用向量表位于 Flash 起点之后 16 KiB
target_compile_definitions(cycling_app PRIVATE
    VECT_TAB_OFFSET=0x4000
)
