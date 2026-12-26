#include "status_bar.hpp"

#include <cutty/ansi/widgets.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace ancy = cutty::ansi;

namespace
{
constexpr int eta_width = 5;       // "00:00"
constexpr int progress_width = 28; // "Completed in 0000.00 seconds"
constexpr int gap = 2;
} // namespace

std::string format_depth(double depth)
{
    if (depth < 10000)
        return std::to_string(static_cast<int>(depth));
    return numbers::to_string(numbers::radius{depth}, 1);
}

std::string format_eta(std::optional<double> seconds)
{
    if (!seconds)
        return "--:--";
    int s = static_cast<int>(std::ceil(std::min(*seconds, 99 * 60 + 59.0)));
    return std::format("{:02}:{:02}", s / 60, s % 60);
}

void status_bar::draw(ancy::writer &w, ancy::position p, int width) const
{
    // These can't be global, because the colours might not have been initialized yet
    const ancy::style normal{.fg = ancy::colour::black, .bg = ancy::colour::white};
    const ancy::style bar{.fg = ancy::colour::blue, .bg = ancy::colour::grey(18)};

    ancy::fill_rect(w, {normal, ' '}, p, {width, 1});

    // Add sections from the right, for as long as there is space
    int right = width - 1;
    auto reserve = [&](int size) {
        right -= size;
        return right >= 1;
    };
    auto text = [&](int x, const std::string &str) {
        w.go_to({p.x + x, p.y});
        w.text(normal, str);
    };

    if (!reserve(progress_width))
        return;

    if (progress.animating)
    {
        // Leave it blank
    }
    else if (completed_seconds)
    {
        auto str = std::format("Completed in {:.2f} seconds", *completed_seconds);
        text(right, str.substr(0, progress_width));
    }
    else
    {
        // The number of points can be too large for an int
        int permille = progress.points_total > 0
                           ? static_cast<int>(1000 * progress.points_completed / progress.points_total)
                           : 0;
        ancy::draw_progress(w, bar, p.x + right, p.y, progress_width - eta_width - 1, permille, 1000);
        text(right + progress_width - eta_width, format_eta(estimated_seconds_remaining(progress)));
    }

    // These are padded so that the other sections don't move around
    auto radius = std::format("{:<15}", "Radius " + numbers::to_string(progress.radius, 1));
    if (!reserve(static_cast<int>(radius.size()) + gap))
        return;
    text(right, radius);

    auto depth =
        std::format("{:<17}", "Depth " + format_depth(progress.min_depth) + "-" + format_depth(progress.max_depth));
    if (!reserve(static_cast<int>(depth.size()) + gap))
        return;
    text(right, depth);

    std::string help = "Press 'h' for help";
    if (reserve(static_cast<int>(help.size()) + gap))
        text(1, help);
}
