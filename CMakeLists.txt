cmake_minimum_required(VERSION 3.15)
project(MagicSplats CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Режим сборки по умолчанию (можно переопределить через -DCMAKE_BUILD_TYPE)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Поиск OpenCV
find_package(OpenCV REQUIRED COMPONENTS core imgproc highgui videoio)

# Логика эффекта, общая для приложения и тестов
add_library(magic_blob STATIC src/MagicBlob.cpp)
target_include_directories(magic_blob PUBLIC src ${OpenCV_INCLUDE_DIRS})
target_link_libraries(magic_blob PUBLIC ${OpenCV_LIBS})

# Основной исполняемый файл
add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE magic_blob)

# Тесты (отключаются через -DBUILD_TESTING=OFF)
include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(${PROJECT_NAME}_test
        tests/test_opencv.cpp
        tests/test_gaussian.cpp
    )
    target_link_libraries(${PROJECT_NAME}_test PRIVATE
        magic_blob
        GTest::GTest
        GTest::Main
    )
    add_test(NAME ${PROJECT_NAME}_test COMMAND ${PROJECT_NAME}_test)
endif()
