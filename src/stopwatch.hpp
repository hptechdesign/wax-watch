// A simple start/stop/reset timer that adds up running time.
#pragma once

#include <cstdint>

class Stopwatch
{
public:
  void start(uint32_t now_ms)
  {
    if (!running_)
    {
      running_ = true;
      started_ms_ = now_ms;
    }
  }

  void stop(uint32_t now_ms)
  {
    if (running_)
    {
      total_ms_ += now_ms - started_ms_;
      running_ = false;
    }
  }

  void toggle(uint32_t now_ms) { running_ ? stop(now_ms) : start(now_ms); }

  void reset()
  {
    running_ = false;
    total_ms_ = 0;
  }

  uint32_t elapsed_ms(uint32_t now_ms) const
  {
    return running_ ? total_ms_ + (now_ms - started_ms_) : total_ms_;
  }

  bool running() const { return running_; }
  bool started() const { return running_ || total_ms_ > 0; }

private:
  bool running_ = false;
  uint32_t started_ms_ = 0;
  uint32_t total_ms_ = 0;
};
