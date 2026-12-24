cmake_minimum_required(VERSION 3.15)
project(MagicSplats CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Режим сборки по умолчанию (можно переопределить через -DCMAKE_BUILD_TYPE)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Поиск OpenCV
find_package(OpenCV REQUIRED COMPONENTS core imgproc dnn highgui videoio)
if(OpenCV_VERSION VERSION_LESS 4.10)
    message(FATAL_ERROR "OpenCV 4.10+ is required to load the hand model, found ${OpenCV_VERSION}")
endif()

# Путь к моделям, которые скачивает download_models.sh
set(MODEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/models" CACHE PATH "Directory with hand tracking models")
configure_file(include/config.h.in config.h @ONLY)

# Логика эффекта, общая для приложения и тестов
add_library(magic_core STATIC
    src/Gesture.cpp
    src/GestureEffect.cpp
    src/GlowCanvas.cpp
    src/HandEffects.cpp
    src/HandTracker.cpp
    src/MagicBlob.cpp
)
target_include_directories(magic_core PUBLIC
    src
    ${CMAKE_CURRENT_BINARY_DIR}
    ${OpenCV_INCLUDE_DIRS}
)
target_link_libraries(magic_core PUBLIC ${OpenCV_LIBS})

# Основной исполняемый файл
add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE magic_core)

# Тесты (отключаются через -DBUILD_TESTING=OFF)
include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(${PROJECT_NAME}_test
        tests/test_opencv.cpp
        tests/test_gaussian.cpp
        tests/test_canvas.cpp
        tests/test_gesture.cpp
        tests/test_effects.cpp
        tests/test_tracker.cpp
    )
    target_compile_definitions(${PROJECT_NAME}_test PRIVATE
        TEST_IMAGES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/imgs"
    )
    target_link_libraries(${PROJECT_NAME}_test PRIVATE
        magic_core
        GTest::GTest
        GTest::Main
    )
    add_test(NAME ${PROJECT_NAME}_test COMMAND ${PROJECT_NAME}_test)
endif()
