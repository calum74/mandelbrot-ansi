#pragma once

#include "background_task.hpp"
#include "options.hpp"
#include "status_bar.hpp"

#include <animated_renderer.hpp>
#include <cutty/ansi/window.hpp>

#include <atomic>
#include <optional>

// Displays a fractal and a status bar in a window
class viewer : public cutty::ansi::widget, fractals::view_listener
{
  public:
    viewer(cutty::ansi::window &w, const options &o);
    ~viewer();

    // Events from the window
    void key_press(char32_t key) override;
    void mouse_click(cutty::ansi::position p, cutty::ansi::mouse_flags) override;
    void mouse_release(cutty::ansi::position p, cutty::ansi::mouse_flags) override;
    void mouse_move(cutty::ansi::position p, cutty::ansi::mouse_flags) override;
    void mouse_scroll(cutty::ansi::position p, cutty::ansi::mouse_flags) override;
    void on_resize(cutty::ansi::size s) override;
    void on_timer() override;
    void draw(cutty::ansi::writer &w) override;

    fractals::AnimatedRenderer &get_renderer();

  private:
    // Called on other threads by the renderer
    void calculation_started(numbers::radius, int max_iterations) override;
    void values_changed() override;
    void calculation_finished(const fractals::calculation_metrics &) override;
    void animation_finished(const fractals::calculation_metrics &) override;

    void resize(cutty::ansi::size s);
    void update_status();
    void draw_image(cutty::ansi::writer &w);
    void draw_status(cutty::ansi::writer &w);
    void draw_help(cutty::ansi::writer &w);

    void set_fractal(const fractals::fractal &f);
    void go_home();
    void find_center();

    // Stops zooming, if necessary. Returns true if it was.
    bool stop_animation();

    // Returns the position in the image at the middle of a character
    cutty::ansi::position to_pixel(cutty::ansi::position p) const;
    bool is_in_image(cutty::ansi::position p) const;
    void set_cursor(cutty::ansi::position p);

    cutty::ansi::window &m_window;
    const options m_options;

    cutty::ansi::size m_window_size, m_image_size;
    status_bar m_status;
    bool m_show_help = false;

    // The position of the mouse in pixels
    cutty::ansi::position m_cursor;
    // Whether the left button is down, and was pressed on the image
    bool m_pressed = false;
    // If releasing the button should start zooming
    bool m_click_can_zoom = false;

    // The view being searched for a center, if any
    std::optional<fractals::view_coords> m_center_search;

    // If a redraw is already on its way
    std::atomic<bool> m_redraw_posted = false;

    // These are destroyed first, because they use other threads
    fractals::AnimatedRenderer m_renderer;
    background_task m_center_task;
};
