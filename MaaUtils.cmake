set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(BUILD_MAA_UTILS "build maa utils" ON)
option(MAAUTILS_FIND_ORT "find fastdeploy_ppocr and ONNXRuntime" ON)
option(WITH_RPATH_LIBRARY "with rpath library for linux" ${LINUX})

if(WITH_RPATH_LIBRARY AND NOT DEFINED RPATH_LIBRARY_INSTALL_DIR)
    set(RPATH_LIBRARY_INSTALL_DIR bin)
endif()

set(Boost_NO_WARN_NEW_VERSIONS ON)

# set(CMAKE_EXPORT_COMPILE_COMMANDS ON) see below
set(MAAUTILS_DIR ${CMAKE_CURRENT_LIST_DIR})

list(APPEND CMAKE_MODULE_PATH "${MAAUTILS_DIR}/cmake/modules")
if(NOT DEFINED MAADEPS_DIR)
    set(MAADEPS_DIR ${MAAUTILS_DIR}/MaaDeps)
endif()
include(${MAADEPS_DIR}/maadeps.cmake)

# Basic compile and link configuration
include(${MAAUTILS_DIR}/cmake/config.cmake)
include(${MAAUTILS_DIR}/cmake/utils.cmake)
include(${MAAUTILS_DIR}/cmake/version.cmake)

find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs)
find_package(Boost REQUIRED CONFIG COMPONENTS system regex)
find_package(ZLIB REQUIRED)
if(MAAUTILS_FIND_ORT)
    find_package(fastdeploy_ppocr REQUIRED)
    find_package(ONNXRuntime REQUIRED)
endif()

find_program(CCACHE_PROG ccache)

if(CCACHE_PROG)
    message("Find ccache at ${CCACHE_PROG}")

    if(ENABLE_CCACHE)
        set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_PROG})
        set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROG})
    endif()
endif()

include_directories(${MAAUTILS_DIR}/include)

if(BUILD_MAA_UTILS)
    add_subdirectory(${MAAUTILS_DIR}/source ${CMAKE_CURRENT_BINARY_DIR}/MaaUtils)
endif()
