cmake_minimum_required(VERSION 3.22.1)

# رفع معيار C++ إلى 17 لأن مكتبة llama.cpp تتطلبه
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

project("${APP_LIB_NAME}")

# تضمين raylib و raymob
add_subdirectory(${CMAKE_SOURCE_DIR}/deps/raylib)
add_subdirectory(${CMAKE_SOURCE_DIR}/deps/raymob)

# إعدادات بناء llama.cpp بدون أمثلة أو اختبارات
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_COMMON OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/llama.cpp)

# جمع ملفات مشروعك فقط واستبعاد deps و llama.cpp
file(GLOB_RECURSE SOURCES "${CMAKE_SOURCE_DIR}/*.c" "${CMAKE_SOURCE_DIR}/*.cpp")
list(FILTER SOURCES EXCLUDE REGEX "${CMAKE_SOURCE_DIR}/deps/.*")
list(FILTER SOURCES EXCLUDE REGEX "${CMAKE_SOURCE_DIR}/llama.cpp/.*")

include_directories(${ANDROID_NDK}/sources/android/native_app_glue/)
list(APPEND SOURCES ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)

# إنشاء مكتبة التطبيق
add_library(${APP_LIB_NAME} SHARED ${SOURCES})

target_compile_definitions(${APP_LIB_NAME} PRIVATE PLATFORM_ANDROID)

if(CMAKE_BUILD_TYPE MATCHES "Debug")
    target_compile_definitions(${APP_LIB_NAME} PRIVATE _DEBUG DEBUG)
endif()

# إضافة مسارات ملفات الترويسة (Headers)
target_include_directories(${APP_LIB_NAME} PRIVATE 
    "${CMAKE_SOURCE_DIR}/deps/raylib"
    "${CMAKE_SOURCE_DIR}/deps/raymob"
    "${CMAKE_SOURCE_DIR}/llama.cpp/include"
    "${CMAKE_SOURCE_DIR}/llama.cpp/ggml/include"
)

# ربط جميع المكتبات مع هدف التطبيق الصحيح (${APP_LIB_NAME})
target_link_libraries(${APP_LIB_NAME} raylib raymoblib llama)
