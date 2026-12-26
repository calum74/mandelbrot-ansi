#include "background_task.hpp"

background_task::~background_task()
{
    cancel();
}

void background_task::start(job j)
{
    cancel();
    m_thread = std::thread([this, j = std::move(j)] { j(m_stop); });
}

void background_task::cancel()
{
    if (m_thread.joinable())
    {
        m_stop = true;
        m_thread.join();
        m_stop = false;
    }
}
