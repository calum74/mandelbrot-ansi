#pragma once

#include <cutty/ansi/bitmap.hpp>

#include <optional>
#include <stdexcept>
#include <string>

struct options
{
    int threads = 4; // 0 for all hardware threads
    cutty::ansi::bitmap_style pixels = cutty::ansi::c_1x2;
    std::optional<double> cell_aspect; // Height/width of a character
    bool help = false;
};

struct invalid_option : std::runtime_error
{
    using runtime_error::runtime_error;
};

// Throws invalid_option
options parse_options(int argc, const char *const *argv);

std::string options_help();
