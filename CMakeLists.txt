cmake_minimum_required(VERSION 3.15)
project(RepoHax LANGUAGES CXX)

# Настройки стандарта C++
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(MSVC)
    string(REPLACE "/Ob0" "/Ob1" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

add_compile_definitions(UNICODE _UNICODE)

file(GLOB_RECURSE SRC_FILES 
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/*.h"
    "${CMAKE_SOURCE_DIR}/third_party/*.cpp"
    "${CMAKE_SOURCE_DIR}/third_party/*.c"
    "${CMAKE_SOURCE_DIR}/third_party/*.h"
)

list(FILTER SRC_FILES EXCLUDE REGEX "${CMAKE_SOURCE_DIR}/build/.*")

# Указываем CMake, где искать заголовочные файлы (.h)
# Добавляем саму папку src, чтобы файлы внутри подпапок могли легко инклудить друг друга
include_directories(
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/third_party
)

# Явно перечисляем все исходные файлы проекта.
# Если в папках hooks или overlay появятся .cpp файлы, просто допишите их сюда через пробел.
add_library(RepoHax SHARED ${SRC_FILES})

if(MSVC)
    set_target_properties(RepoHax PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
        INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON
    )

    # /Zi нужен в Release, чтобы SizeBench получил полные приватные символы в .pdb
    target_compile_options(RepoHax PRIVATE
        "$<$<CONFIG:Release>:/Zi>"
    )

    target_link_options(RepoHax PRIVATE
        "$<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:/INCREMENTAL:NO;/OPT:REF;/OPT:ICF;/DEBUG:FULL>"
    )
endif()


# Настройка Precompiled Headers (Precompiled заголовок pch.h), так как у вас есть pch.cpp/.h
# Это ускорит компиляцию в разы, как это было в Visual Studio
target_precompile_headers(RepoHax PRIVATE src/pch.h)

foreach(source_file IN LISTS SRC_FILES)
    # 1. Отключаем внедрение PCH в сторонние файлы (чтобы макросы вроде HAXGUI работали)
    if(source_file MATCHES "${CMAKE_SOURCE_DIR}/third_party/")
        set_source_files_properties(${source_file} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    endif()

    # 2. ИСПРАВЛЕНИЕ LNK2019: Форсируем компиляцию .c файлов как C++ (CXX)
    if(source_file MATCHES "\\.c$")
        set_source_files_properties(${source_file} PROPERTIES LANGUAGE CXX)
    endif()
endforeach()

target_compile_options(RepoHax PRIVATE
    $<$<CONFIG:Debug>:/Ob1>
)