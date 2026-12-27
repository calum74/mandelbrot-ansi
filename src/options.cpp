#include "options.hpp"

#include <charconv>
#include <format>
#include <string_view>

namespace ancy = cutty::ansi;

namespace
{
constexpr struct
{
    std::string_view name;
    ancy::bitmap_style style;
} pixel_formats[] = {
    {"1x1", ancy::c_1x1}, {"1x2", ancy::c_1x2}, {"2x2", ancy::c_2x2}, {"2x3", ancy::c_2x3}, {"2x4", ancy::c_2x4},
    {"braille", ancy::c_braille},
};

int parse_int(std::string_view name, std::string_view value)
{
    int result = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), result);
    if (error != std::errc{} || end != value.data() + value.size())
        throw invalid_option(std::format("Invalid number '{}' for {}", value, name));
    return result;
}

double parse_double(std::string_view name, const std::string &value)
{
    // std::from_chars isn't available for doubles in all standard libraries
    try
    {
        std::size_t end = 0;
        double result = std::stod(value, &end);
        if (end == value.size())
            return result;
    }
    catch (const std::logic_error &)
    {
    }
    throw invalid_option(std::format("Invalid number '{}' for {}", value, name));
}
} // namespace

options parse_options(int argc, const char *const *argv)
{
    options result;
    for (int i = 1; i < argc; ++i)
    {
        // Accept `--name value` and `--name=value`
        std::string name = argv[i];
        std::optional<std::string> attached;
        if (auto equals = name.find('='); equals != std::string::npos)
        {
            attached = name.substr(equals + 1);
            name.resize(equals);
        }

        auto value = [&]() -> std::string {
            if (attached)
                return *attached;
            if (i + 1 == argc)
                throw invalid_option(std::format("Missing value for {}", name));
            return argv[++i];
        };

        if (!attached && (name == "--help" || name == "-h"))
        {
            result.help = true;
        }
        else if (name == "--threads")
        {
            result.threads = parse_int(name, value());
            if (result.threads < 0 || result.threads > 1024)
                throw invalid_option("--threads must be between 0 and 1024");
        }
        else if (name == "--pixels")
        {
            auto str = value();
            bool found = false;
            for (auto &format : pixel_formats)
            {
                if (format.name == str)
                {
                    result.pixels = format.style;
                    found = true;
                }
            }
            if (!found)
                throw invalid_option(std::format("Unknown pixel format '{}'", str));
        }
        else if (name == "--cell-aspect")
        {
            auto aspect = parse_double(name, value());
            if (!(aspect >= 0.1 && aspect <= 10))
                throw invalid_option("--cell-aspect must be between 0.1 and 10");
            result.cell_aspect = aspect;
        }
        else
        {
            throw invalid_option(std::format("Unknown option '{}'", argv[i]));
        }
    }
    return result;
}

std::string options_help()
{
    return R"(Usage: mandelbrot [options]

Explore the Mandelbrot set in a terminal. Press 'h' to list the controls.

Options:
  --threads <n>          Number of calculation threads (default 4, 0 for all)
  --pixels <format>      Pixels per character, across x down (default 2x2)
                           1x1, 1x2       exact colours
                           2x2, 2x3, 2x4  more detail, but approximate colours
                           braille        like 2x4, but drawn as dots
                         2x3 and 2x4 need Unicode 13 and 16 support
  --cell-aspect <ratio>  Height/width of a character. The default is to ask the
                         terminal, or 2 if it doesn't say.
  --help                 Show this message
)";
}
