#include "options.hpp"
#include "viewer.hpp"

#include <cutty/ansi/window.hpp>

#include <cstdlib>
#include <exception>
#include <iostream>

int main(int argc, char **argv)
{
    try
    {
        auto opts = parse_options(argc, argv);
        if (opts.help)
        {
            std::cout << options_help();
            return EXIT_SUCCESS;
        }

        cutty::ansi::window window;
        viewer v(window, opts);
        window.run();
        return EXIT_SUCCESS;
    }
    catch (const invalid_option &ex)
    {
        std::cerr << "mandelbrot: " << ex.what() << "\nTry 'mandelbrot --help'\n";
    }
    catch (const std::exception &ex)
    {
        // The window has been closed, so this is visible
        std::cerr << "mandelbrot: " << ex.what() << std::endl;
    }
    return EXIT_FAILURE;
}
