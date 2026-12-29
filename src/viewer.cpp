#include "viewer.hpp"

#include <calculation_metrics.hpp>
#include <cutty/ansi/bitmap.hpp>
#include <cutty/ansi/raw.hpp>
#include <cutty/ansi/widgets.hpp>
#include <mandelbrot.hpp>
#include <rotational_center.hpp>

#include <algorithm>
#include <chrono>
#include <string_view>
#include <vector>

namespace ancy = cutty::ansi;

using namespace std::chrono_literals;

namespace
{
// How often to update the status bar
constexpr auto update_interval = 33ms;

// How much to zoom for each step of the mouse wheel. This is less than a click of a mouse wheel in
// mandelbrot-qt, because terminals send many more steps when using a touchpad.
constexpr double wheel_zoom = 0.8;

constexpr std::string_view help_text[][2] = {
    {"Z", "Zoom in at the cursor"},
    {"X", "Zoom out at the cursor"},
    {"C or click", "Start/stop zooming continuously at the cursor"},
    {"Mouse wheel", "Zoom in/out at the cursor"},
    {"Drag", "Pan"},
    {"F", "Find the Mandelbrot at the center of the image"},
    {"0", "Go home"},
    {"", ""},
    {"2", "Mandelbrot set"},
    {"3", "Cubic Mandelbrot"},
    {"4-7", "Mandelbrot of power 4-7"},
    {"", ""},
    {"R", "Recolour the palette"},
    {"E", "Enhance the palette to suit the current image"},
    {"A", "Turn shading on/off"},
    {"", ""},
    {"H", "Show/hide this help"},
    {"Q", "Quit"},
};
} // namespace

viewer::viewer(ancy::window &w, const options &o) : widget(&w), m_window(w), m_options(o), m_renderer(*this)
{
    m_renderer.set_animation_speed(750ms, true);
    m_renderer.set_threading(o.threads);
    m_renderer.enable_shading(false);
    // Finding a symmetry often takes longer than the orbit tree needs to calculate the whole image
    m_renderer.enable_orbit_tree(true);
    m_renderer.enable_symmetry(false);
    resize(w.dimensions());
}

viewer::~viewer() = default;

fractals::AnimatedRenderer &viewer::get_renderer()
{
    return m_renderer;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Events from the renderer, which are on other threads

void viewer::calculation_started(numbers::radius, int)
{
    m_window.post([this] {
        m_status.completed_seconds.reset();
        m_window.set_timer(update_interval);
        update_status();
    });
}

void viewer::values_changed()
{
    // The image can change faster than it can be drawn
    if (!m_redraw_posted.exchange(true))
    {
        m_window.post([this] {
            m_redraw_posted = false;
            if (!m_show_help)
                draw_image(m_window);
        });
    }
}

void viewer::calculation_finished(const fractals::calculation_metrics &metrics)
{
    if (metrics.fully_evaluated)
    {
        m_window.post([this, seconds = metrics.render_time_seconds] {
            // Ignore this if another calculation has started in the meantime
            if (!m_renderer.get_progress().calculating)
                m_status.completed_seconds = seconds;
            update_status();
        });
        // The palette has changed
        values_changed();
    }
}

void viewer::animation_finished(const fractals::calculation_metrics &)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Events from the window

void viewer::on_timer()
{
    update_status();
    if (!m_status.progress.calculating && !m_status.progress.animating)
        m_window.set_timer(0ms);
}

void viewer::on_resize(ancy::size s)
{
    resize(s);
}

void viewer::key_press(char32_t key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';

    if (key == 'q')
    {
        m_window.quit();
        return;
    }

    if (key == 'h')
    {
        m_show_help = !m_show_help;
        draw(m_window);
        return;
    }

    if (m_show_help)
        return;

    switch (key)
    {
    case 'z':
        m_renderer.smooth_zoom_in();
        break;
    case 'x':
        stop_animation();
        m_renderer.zoom(2.0, m_cursor.x, m_cursor.y, false);
        break;
    case 'c':
        m_renderer.zoom_at_cursor();
        break;
    case 'f':
        find_center();
        break;
    case 'r':
        m_renderer.recolour_palette();
        draw_image(m_window);
        break;
    case 'e':
        m_renderer.scale_palette();
        draw_image(m_window);
        break;
    case 'a':
        m_renderer.enable_shading(!m_renderer.shading_enabled());
        draw_image(m_window);
        break;
    case '0':
        go_home();
        break;
    case '2':
        set_fractal(mandelbrot_fractal);
        break;
    case '3':
        set_fractal(mandelbrot3_fractal);
        break;
    case '4':
        set_fractal(mandelbrot4_fractal);
        break;
    case '5':
        set_fractal(mandelbrot5_fractal);
        break;
    case '6':
        set_fractal(mandelbrot6_fractal);
        break;
    case '7':
        set_fractal(mandelbrot7_fractal);
        break;
    }
}

void viewer::mouse_click(ancy::position p, ancy::mouse_flags f)
{
    if (m_show_help || f.button != 0 || !is_in_image(p))
        return;

    set_cursor(p);
    m_pressed = true;
    m_click_can_zoom = !stop_animation();
}

void viewer::mouse_release(ancy::position p, ancy::mouse_flags f)
{
    if (f.button != 0 || !m_pressed)
        return;

    m_pressed = false;
    if (m_click_can_zoom && !m_show_help && to_pixel(p) == m_cursor)
        m_renderer.zoom_at_cursor();
}

void viewer::mouse_move(ancy::position p, ancy::mouse_flags f)
{
    if (m_show_help)
        return;

    if (m_pressed && f.button == 0)
    {
        auto from = m_cursor;
        set_cursor(p);
        if (from != m_cursor)
        {
            m_click_can_zoom = false;
            m_renderer.scroll(from.x - m_cursor.x, from.y - m_cursor.y);
        }
    }
    else
    {
        // The button could have been released outside of the terminal
        m_pressed = false;
        set_cursor(p);
    }
}

void viewer::mouse_scroll(ancy::position p, ancy::mouse_flags f)
{
    if (m_show_help || !f.wheel_y || !is_in_image(p))
        return;

    stop_animation();
    set_cursor(p);
    m_renderer.zoom(f.wheel_y > 0 ? wheel_zoom : 1.0 / wheel_zoom, m_cursor.x, m_cursor.y, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Actions

bool viewer::stop_animation()
{
    if (!m_renderer.get_progress().animating)
        return false;
    m_renderer.cancel_animations();
    return true;
}

void viewer::set_fractal(const fractals::fractal &f)
{
    stop_animation();
    m_renderer.set_fractal(f, m_renderer.fractal_family() != f.family());
}

void viewer::go_home()
{
    stop_animation();
    m_renderer.reset_palette();
    m_renderer.set_coords(m_renderer.initial_coords());
}

void viewer::find_center()
{
    fractals::view_coords coords;
    m_renderer.view.copy_coords(coords, true);

    // Don't restart the search if the key is held down
    if (m_center_search && m_center_search->x == coords.x && m_center_search->y == coords.y &&
        m_center_search->r == coords.r)
        return;

    m_center_search = coords;
    m_center_task.start([this, coords, power = m_renderer.view.get_fractal_power()](std::atomic<bool> &stop) {
        auto center = fractals::find_rotational_center(coords, power, stop);
        if (stop)
            return;
        m_window.post([this, coords, power, center] {
            m_center_search.reset();
            // Does nothing if the view has changed in the meantime
            if (center && power == m_renderer.view.get_fractal_power())
                m_renderer.zoom_to(coords, *center);
        });
    });
}

void viewer::resize(ancy::size s)
{
    stop_animation();

    // The last row is the status bar
    m_window_size = s;
    ancy::size image_cells{std::max(s.w, 1), std::max(s.h - 1, 1)};
    m_image_size = ancy::bitmap_size(image_cells, m_options.pixels);

    // The size of the font could also have changed
    auto cell_aspect = m_options.cell_aspect ? *m_options.cell_aspect : ancy::get_cell_aspect();
    double across = double(m_image_size.w) / image_cells.w;
    double down = double(m_image_size.h) / image_cells.h;

    m_renderer.resize(m_image_size.w, m_image_size.h, cell_aspect * across / down);

    // Until the mouse moves
    m_cursor = {m_image_size.w / 2, m_image_size.h / 2};
    m_renderer.set_cursor(m_cursor.x, m_cursor.y);

    m_renderer.calculate_async();
    draw(m_window);
}

bool viewer::is_in_image(ancy::position p) const
{
    return p.x >= 0 && p.x < m_window_size.w && p.y >= 0 && p.y < m_window_size.h - 1;
}

ancy::position viewer::to_pixel(ancy::position p) const
{
    auto cell = ancy::bitmap_size({1, 1}, m_options.pixels);
    return {std::clamp(p.x * cell.w + cell.w / 2, 0, m_image_size.w - 1),
            std::clamp(p.y * cell.h + cell.h / 2, 0, m_image_size.h - 1)};
}

void viewer::set_cursor(ancy::position p)
{
    m_cursor = to_pixel(p);
    m_renderer.set_cursor(m_cursor.x, m_cursor.y);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Drawing

void viewer::draw(ancy::writer &w)
{
    if (m_show_help)
        draw_help(w);
    else
        draw_image(w);
    draw_status(w);
}

void viewer::draw_image(ancy::writer &w)
{
    ancy::bitmap image(m_image_size);
    std::vector<fractals::RGB> row(m_image_size.w);
    for (int y = 0; y < m_image_size.h; ++y)
    {
        m_renderer.get_colours(y, true, row.data()); // Only has shadows if shading is enabled
        for (int x = 0; x < m_image_size.w; ++x)
        {
            auto c = row[x];
            image[{x, y}] = ancy::colour::rgb(fractals::red(c), fractals::green(c), fractals::blue(c));
        }
    }
    ancy::draw_bitmap(w, {0, 0}, image, ancy::colour::rgb(0, 0, 0), m_options.pixels);

    // If the window only has one row, then the status bar covers the image
    if (m_window_size.h <= 1)
        draw_status(w);
}

void viewer::update_status()
{
    m_status.progress = m_renderer.get_progress();
    draw_status(m_window);
}

void viewer::draw_status(ancy::writer &w)
{
    m_status.draw(w, {0, m_window_size.h - 1}, m_window_size.w);
}

void viewer::draw_help(ancy::writer &w)
{
    ancy::style text{.fg = ancy::colour::white, .bg = ancy::colour::black};
    ancy::style key{.fg = ancy::colour::yellow, .bg = ancy::colour::black};
    const int rows = m_window_size.h - 1;
    ancy::fill_rect(w, {text, ' '}, {0, 0}, {m_window_size.w, rows});

    // Leave out the blank lines if there isn't enough space
    bool compact = rows < static_cast<int>(std::size(help_text)) + 2;
    int y = compact ? 0 : 1;
    for (auto &[name, description] : help_text)
    {
        if (name.empty() && compact)
            continue;
        if (y >= rows)
            break;
        w.go_to({2, y});
        w.text(key, name);
        w.go_to({15, y});
        w.text(text, description);
        ++y;
    }
}
