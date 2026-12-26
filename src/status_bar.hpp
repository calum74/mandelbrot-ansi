#pragma once

#include <calculation_progress.hpp>
#include <cutty/ansi/writer.hpp>

#include <optional>
#include <string>

std::string format_depth(double depth);
std::string format_eta(std::optional<double> seconds);

struct status_bar
{
    fractals::calculation_progress progress;

    // How long the last calculation took, once it has finished
    std::optional<double> completed_seconds;

    // Fills one row of the screen
    void draw(cutty::ansi::writer &w, cutty::ansi::position p, int width) const;
};
