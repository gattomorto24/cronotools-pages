cmake_minimum_required(VERSION 3.22.1)
project(crono_native C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(NATIVE_APP_GLUE "${ANDROID_NDK}/sources/android/native_app_glue")
add_library(android_native_app_glue STATIC
    "${NATIVE_APP_GLUE}/android_native_app_glue.c")
target_include_directories(android_native_app_glue PUBLIC "${NATIVE_APP_GLUE}")

add_library(crono_native SHARED
    main.c app.c pages.c tools.c ui.c gfx.c font.c icons.c platform.c media.c imaging.c qr.c
    content.c catalog.c release_notes.c utilities.c updates.c)
target_include_directories(crono_native PRIVATE "${NATIVE_APP_GLUE}")
target_compile_options(crono_native PRIVATE -Wall -Wextra -Wpedantic -Werror=return-type -Werror=implicit-function-declaration)
target_compile_definitions(crono_native PRIVATE _GNU_SOURCE)
# NativeActivity cerca ANativeActivity_onCreate nella libreria: senza questo flag
# il linker scarta native_app_glue e l'app va in crash all'avvio.
target_link_options(crono_native PRIVATE "-uANativeActivity_onCreate")
target_link_libraries(crono_native
    android_native_app_glue
    android
    log
    jnigraphics
    EGL
    GLESv2
    mediandk
    z
    m)
