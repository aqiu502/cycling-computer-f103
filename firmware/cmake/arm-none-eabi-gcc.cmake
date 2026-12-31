# 指定目标没有桌面操作系统
set(CMAKE_SYSTEM_NAME Generic)

# 指定目标处理器架构
set(CMAKE_SYSTEM_PROCESSOR arm)

# 搜索 STM32Cube 插件内的 ARM-GCC 安装目录
file(GLOB _ST_GCC_DIRS
    "$ENV{LOCALAPPDATA}/stm32cube/bundles/gnu-tools-for-stm32/*/bin"
)
list(REVERSE _ST_GCC_DIRS)

find_program(ARM_GCC_C   NAMES arm-none-eabi-gcc    HINTS ${_ST_GCC_DIRS} REQUIRED)
find_program(ARM_GCC_CXX NAMES arm-none-eabi-g++    HINTS ${_ST_GCC_DIRS} REQUIRED)
find_program(ARM_OBJCOPY NAMES arm-none-eabi-objcopy HINTS ${_ST_GCC_DIRS} REQUIRED)
find_program(ARM_SIZE    NAMES arm-none-eabi-size   HINTS ${_ST_GCC_DIRS} REQUIRED)

# 指定 C、汇编、C++ 编译器及辅助工具
set(CMAKE_C_COMPILER   "${ARM_GCC_C}")
set(CMAKE_ASM_COMPILER "${ARM_GCC_C}")
set(CMAKE_CXX_COMPILER "${ARM_GCC_CXX}")
set(CMAKE_OBJCOPY      "${ARM_OBJCOPY}")
set(CMAKE_SIZE         "${ARM_SIZE}")

# 编译器检查阶段先生成静态库
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 设置生成程序文件的后缀
set(CMAKE_EXECUTABLE_SUFFIX_C   ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")