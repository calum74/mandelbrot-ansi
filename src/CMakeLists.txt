# Everything except main(), so that it can be tested
add_library(viewer STATIC
    background_task.cpp
    background_task.hpp
    options.cpp
    options.hpp
    status_bar.cpp
    status_bar.hpp
    viewer.cpp
    viewer.hpp)

target_include_directories(viewer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/mandelbrot/include
    ${PROJECT_SOURCE_DIR}/cutty/include)

target_link_libraries(viewer PUBLIC mandelbrot cutty)

# The mandelbrot submodule already has a target called `mandelbrot`
add_executable(mandelbrot-ansi main.cpp)
target_link_libraries(mandelbrot-ansi PRIVATE viewer)
set_target_properties(mandelbrot-ansi PROPERTIES OUTPUT_NAME mandelbrot)

include(GNUInstallDirs)
install(TARGETS mandelbrot-ansi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
