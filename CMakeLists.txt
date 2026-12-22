cmake_minimum_required(VERSION 3.20)
project(PlanetaryStudio LANGUAGES CXX)

add_library(planetary_ser src/ser_reader.cpp)
target_include_directories(planetary_ser PUBLIC include)
target_compile_features(planetary_ser PUBLIC cxx_std_20)
set_target_properties(planetary_ser PROPERTIES CXX_EXTENSIONS OFF)

add_executable(ser_inspect tools/ser_inspect.cpp)
target_link_libraries(ser_inspect PRIVATE planetary_ser)

include(CTest)
if(BUILD_TESTING)
    add_executable(ser_tests tests/ser_tests.cpp)
    target_link_libraries(ser_tests PRIVATE planetary_ser)
    add_test(NAME ser_reader COMMAND ser_tests)
endif()
