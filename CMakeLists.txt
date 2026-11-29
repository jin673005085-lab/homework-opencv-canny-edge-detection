cmake_minimum_required(VERSION 3.16)
project(canny_edges LANGUAGES CXX)

find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc imgcodecs
             HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../图像旋转/opencv-install")
add_executable(canny_edges main.cpp)
target_compile_features(canny_edges PRIVATE cxx_std_17)
target_link_libraries(canny_edges PRIVATE ${OpenCV_LIBS})
if(MINGW)
    target_link_options(canny_edges PRIVATE -municode)
endif()

enable_testing()
add_test(NAME canny_boundaries COMMAND canny_edges --self-test)
