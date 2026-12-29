#include "options.hpp"
#include "status_bar.hpp"
#include "viewer.hpp"

#include <cutty/test.hpp>
#include <mandelbrot.hpp>
#include <view_parameters.hpp>

#include <chrono>
#include <cmath>
#include <sstream>
#include <thread>
#include <vector>

namespace cy = cutty;
namespace ancy = cutty::ansi;

using namespace std::chrono_literals;

namespace
{
options parse(std::vector<const char *> args)
{
    args.insert(args.begin(), "mandelbrot");
    return parse_options(static_cast<int>(args.size()), args.data());
}

// Records what is on the screen
class screen : public ancy::window
{
  public:
    explicit screen(ancy::size s) : window(s, stream()), m_size(s), chars(s.w * s.h)
    {
    }

    using window::put;
    void put(const ancy::character &ch, ancy::position p) override
    {
        // Windows are clipped
        if (p.x >= 0 && p.x < m_size.w && p.y >= 0 && p.y < m_size.h)
            chars[p.x + p.y * m_size.w] = ch;
        window::put(ch, p);
    }

    std::string row(int y) const
    {
        std::string result;
        for (int x = 0; x < m_size.w; ++x)
        {
            auto ch = chars[x + y * m_size.w].ch;
            result += ch < 128 ? static_cast<char>(ch) : '#';
        }
        return result;
    }

    std::string all() const
    {
        std::string result;
        for (int y = 0; y < m_size.h; ++y)
            result += row(y) + '\n';
        return result;
    }

    static std::ostream &stream()
    {
        static std::stringstream s;
        return s;
    }

    ancy::size m_size;
    std::vector<ancy::character> chars;
};

void wait(viewer &v)
{
    auto deadline = std::chrono::steady_clock::now() + 20s;
    while (true)
    {
        auto p = v.get_renderer().get_progress();
        if (!p.calculating && !p.animating)
            break;
        cy::check(std::chrono::steady_clock::now() < deadline, "Timed out");
        std::this_thread::sleep_for(1ms);
    }
}

bool contains(const std::string &str, const char *text)
{
    return str.find(text) != std::string::npos;
}

double radius(viewer &v)
{
    return std::exp(v.get_renderer().radius().ln_r());
}

constexpr ancy::mouse_flags left{.valid = true, .button = 0};
constexpr ancy::mouse_flags wheel_up{.valid = true, .scroll = true, .wheel_y = 1};
} // namespace

void test_options()
{
    cy::check_equal(parse({}).threads, 4);
    cy::check(parse({}).pixels == ancy::c_2x2);
    cy::check(!parse({}).cell_aspect);
    cy::check_equal(parse({"--threads", "8"}).threads, 8);
    cy::check_equal(parse({"--threads=0"}).threads, 0);
    cy::check(parse({"--pixels", "1x1"}).pixels == ancy::c_1x1);
    cy::check(parse({"--pixels", "1x2"}).pixels == ancy::c_1x2);
    cy::check(parse({"--pixels", "2x4"}).pixels == ancy::c_2x4);
    cy::check(parse({"--pixels", "braille"}).pixels == ancy::c_braille);
    cy::check_equal(*parse({"--cell-aspect", "2.5"}).cell_aspect, 2.5);
    cy::check(parse({"--help"}).help);

    for (auto args : std::vector<std::vector<const char *>>{{"--threads"},
                                                            {"--threads", "x"},
                                                            {"--threads", "4x"},
                                                            {"--threads", "-1"},
                                                            {"--pixels", "3x3"},
                                                            {"--cell-aspect", "0"},
                                                            {"--cell-aspect", "nan"},
                                                            {"--cell-aspect", ""},
                                                            {"--unknown"},
                                                            {"file"}})
        cy::check_throws<invalid_option>([&] { parse(args); });
}

void test_formats()
{
    cy::check_equal(format_eta({}), "--:--");
    cy::check_equal(format_eta(0.0), "00:00");
    cy::check_equal(format_eta(61.5), "01:02");
    cy::check_equal(format_eta(1e9), "99:59");
    cy::check_equal(format_depth(123.7), "123");
    cy::check_equal(format_depth(9999), "9999");
    cy::check(contains(format_depth(1500000), "e"));
}

void test_status_bar()
{
    status_bar s;
    s.progress.min_depth = 12;
    s.progress.max_depth = 345;
    s.progress.points_completed = 50;
    s.progress.points_total = 100;

    screen wide({100, 1});
    s.draw(wide, {0, 0}, 100);
    cy::check(contains(wide.row(0), "Press 'h' for help"));
    cy::check(contains(wide.row(0), "Depth 12-345"));
    cy::check(contains(wide.row(0), "Radius "));
    cy::check(contains(wide.row(0), "###########            --:--"));

    // The text is visible
    cy::check(wide.chars[1].style.fg == ancy::colour::black && wide.chars[1].style.bg == ancy::colour::white);

    s.completed_seconds = 1.234;
    s.draw(wide, {0, 0}, 100);
    cy::check(contains(wide.row(0), "Completed in 1.23 seconds"));

    // Blank whilst zooming
    s.progress.animating = true;
    s.draw(wide, {0, 0}, 100);
    cy::check(!contains(wide.row(0), "Completed"));
    s.progress.animating = false;

    // Any size is ok. Sections on the left are removed first.
    for (int width = 1; width < 100; ++width)
    {
        screen narrow({width, 1});
        s.draw(narrow, {0, 0}, width);
        auto row = narrow.row(0);
        cy::check(!contains(row, "Press") || contains(row, "Depth"));
        cy::check(!contains(row, "Depth") || contains(row, "Radius"));
        cy::check(!contains(row, "Radius") || contains(row, "Completed"));
    }
}

void test_aspect_ratio()
{
    // Compare the horizontal and vertical spread of the set (black). Its width and height aren't
    // reliable because the thin parts depend on the resolution.
    for (auto pixels : {ancy::c_1x1, ancy::c_1x2, ancy::c_2x2})
    {
        for (double cell_aspect : {1.0, 2.0, 2.5})
        {
            screen w({200, 101});
            viewer v(w, {.pixels = pixels, .cell_aspect = cell_aspect});
            wait(v);
            auto &values = v.get_renderer().view.values();
            auto &coords = v.get_renderer().view.get_coords();
            double n = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            for (int y = 0; y < values.height(); ++y)
            {
                for (int x = 0; x < values.width(); ++x)
                {
                    // Ignore the thin "needle" on the left. It's only visible if a row of pixels is
                    // exactly on the real axis, and then it's long enough to change the result.
                    auto [cx, cy] = coords.map_point(values.width(), values.height(), x, y);
                    if (values(x, y).value == 0 && cx.to_double() > -1.42)
                    {
                        ++n;
                        x1 += x;
                        x2 += x * x;
                        y1 += y;
                        y2 += y * y;
                    }
                }
            }
            auto cell = ancy::bitmap_size({1, 1}, pixels);
            double width = std::sqrt(x2 / n - x1 * x1 / n / n) / cell.w;
            double height = std::sqrt(y2 / n - y1 * y1 / n / n) / cell.h * cell_aspect;
            cy::check(std::abs(width / height - 1.19) < 0.04, "Wrong shape");
        }
    }
}

void test_help()
{
    screen w({80, 24});
    viewer v(w, {});
    wait(v);
    v.key_press('h');
    cy::check(contains(w.all(), "Zoom in at the cursor"));
    cy::check(contains(w.all(), "Quit"));
    cy::check(contains(w.row(23), "Press 'h' for help") || contains(w.row(23), "Radius"));

    // Other keys do nothing
    auto r = radius(v);
    v.key_press('x');
    cy::check_equal(radius(v), r);

    v.key_press('H');
    cy::check(!contains(w.all(), "Zoom in at the cursor"));

    v.key_press('Q');
    cy::check(w.has_quit());
}

void test_small_windows()
{
    for (int width : {1, 2, 5, 40})
    {
        for (int height : {1, 2, 3, 10})
        {
            screen w({width, height});
            viewer v(w, {});
            wait(v);
            v.draw(w);
            v.key_press('h');
        }
    }
}

void test_zoom()
{
    screen w({80, 25});
    viewer v(w, {.cell_aspect = 2.0});
    wait(v);
    cy::check(std::abs(radius(v) - 2) < 1e-6);

    // Zooming with the wheel doesn't move the point under the cursor
    auto point = [&](ancy::position p) {
        auto &view = v.get_renderer().view;
        auto [x, y] = view.get_coords().map_point(view.width(), view.height(), p.x, p.y);
        return std::pair(x.to_double(), y.to_double());
    };
    auto before = point({41, 11});
    v.mouse_scroll({20, 5}, wheel_up);
    auto after = point({41, 11});
    cy::check(radius(v) < 1.99);
    cy::check(std::abs(before.first - after.first) < 1e-6 && std::abs(before.second - after.second) < 1e-6);
    wait(v);

    // The status bar isn't part of the image
    auto r = radius(v);
    v.mouse_scroll({20, 24}, wheel_up);
    cy::check_equal(radius(v), r);

    v.key_press('0');
    cy::check(std::abs(radius(v) - 2) < 1e-6);
    wait(v);
    v.key_press('z');
    wait(v);
    cy::check(std::abs(radius(v) - 1) < 1e-6);
    v.key_press('x');
    cy::check(std::abs(radius(v) - 2) < 1e-6);
}

void test_drag()
{
    screen w({80, 25});
    viewer v(w, {.cell_aspect = 2.0});
    wait(v);
    auto x = v.get_renderer().view.get_coords().x.to_double();
    auto y = v.get_renderer().view.get_coords().y.to_double();
    v.mouse_click({10, 10}, left);
    v.mouse_move({14, 13}, left);
    v.mouse_release({14, 13}, left);

    // The image is 24 characters high, and 4 units
    cy::check(std::abs(v.get_renderer().view.get_coords().x.to_double() - (x - 4 / 12.0 * 1.0)) < 1e-6);
    cy::check(std::abs(v.get_renderer().view.get_coords().y.to_double() - (y + 3 / 12.0 * 2.0)) < 1e-6);
    // This isn't a click
    cy::check(!v.get_renderer().get_progress().animating);
}

void test_click()
{
    screen w({80, 25});
    viewer v(w, {});
    wait(v);
    v.mouse_click({10, 10}, left);
    v.mouse_release({10, 10}, left);
    cy::check(v.get_renderer().get_progress().animating);

    // Continues to zoom
    auto deadline = std::chrono::steady_clock::now() + 20s;
    while (radius(v) > 0.3)
    {
        cy::check(std::chrono::steady_clock::now() < deadline, "Timed out");
        std::this_thread::sleep_for(10ms);
    }

    // Another click only stops it
    v.mouse_click({10, 10}, left);
    v.mouse_release({10, 10}, left);
    cy::check(!v.get_renderer().get_progress().animating);
    wait(v);
    cy::check(radius(v) < 1);
}

void test_fractals()
{
    screen w({40, 13});
    viewer v(w, {});
    const fractals::fractal *expected[] = {&mandelbrot_fractal,  &mandelbrot3_fractal, &mandelbrot4_fractal,
                                           &mandelbrot5_fractal, &mandelbrot6_fractal, &mandelbrot7_fractal};
    for (int i = 0; i < 6; ++i)
    {
        v.key_press('2' + i);
        cy::check_equal(v.get_renderer().fractal_name(), expected[i]->name());
        wait(v);
    }

    // There's no fractal of power 1
    v.key_press('1');
    cy::check_equal(v.get_renderer().fractal_name(), mandelbrot7_fractal.name());
}

void test_shading()
{
    screen w({40, 13});
    viewer v(w, {});
    wait(v);
    cy::check(!v.get_renderer().shading_enabled());

    // Going home doesn't turn it on
    v.key_press('0');
    wait(v);
    cy::check(!v.get_renderer().shading_enabled());

    v.key_press('a');
    cy::check(v.get_renderer().shading_enabled());
    v.key_press('a');
    cy::check(!v.get_renderer().shading_enabled());
}

void test_shading_whilst_calculating()
{
    // Large and slow, so that there is time to interrupt it
    screen w({400, 200});
    viewer v(w, {});
    auto &renderer = v.get_renderer();
    fractals::view_parameters params;
    params.x = "-0.52892475958706580927278758990604";
    params.y = "-0.66853801918099938242995463616183";
    params.r = "2.2e-18";
    params.max_iterations = 90000;
    const fractals::view_coords coords = params;
    for (int attempt = 0;; ++attempt)
    {
        cy::check(attempt < 100, "The calculation was never interrupted");
        renderer.set_coords(coords);
        // The image appears in tiles, so wait until some of them are displayed
        std::this_thread::sleep_for(60ms + attempt * 10ms);

        // Stop calculating, but keep the image
        renderer.view.set_coords(coords, false);
        const auto &values = renderer.view.values();
        int calculated = 0;
        for (int y = 0; y < values.height(); ++y)
            for (int x = 0; x < values.width(); ++x)
                calculated += values(x, y).error == 0;
        if (!renderer.fully_calculated() && calculated > values.size() / 10)
            break;
    }

    auto draw = [&] {
        v.draw(w);
        std::vector<ancy::character> result = w.chars;
        return result;
    };
    const auto plain = draw();
    v.key_press('a');
    const auto shaded = draw();
    int different = 0;
    for (std::size_t i = 0; i < plain.size(); ++i)
        different += plain[i].style != shaded[i].style;
    cy::check(different > 1000);
}

void test_resize()
{
    screen w({40, 13});
    viewer v(w, {.cell_aspect = 2.0});
    v.key_press('c'); // Resize during an animation
    std::this_thread::sleep_for(50ms);
    v.on_resize({30, 10});
    cy::check(!v.get_renderer().get_progress().animating);
    cy::check_equal(v.get_renderer().view.width(), 60);
    cy::check_equal(v.get_renderer().view.height(), 18);
    wait(v);
}

void test_quit_whilst_busy()
{
    // Exiting stops any calculations, without waiting for them
    for (int i = 0; i < 50; ++i)
    {
        screen w({200, 60});
        viewer v(w, {});
        if (i % 3 == 1)
            v.key_press('c');
        if (i % 3 == 2)
            v.key_press('f');
    }
}

int main(int argc, const char *argv[])
{
    return cy::test(argc, argv,
                    {test_options, test_formats, test_status_bar, test_aspect_ratio, test_help, test_small_windows,
                     test_zoom, test_drag, test_click, test_fractals, test_shading,
                     test_shading_whilst_calculating, test_resize, test_quit_whilst_busy});
}
