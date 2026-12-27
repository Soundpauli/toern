// Generated from controls_defaults.json by scripts/generate_grid_defaults.py.
#pragma once
#include "toern_grid_config.h"

namespace toern_grid {
constexpr Config defaults{
  {
    {2, 1, 1, 1, 3},
    {2, 1, -1, -1, 3},
  },
  {
    {Action::CopyOrPastePage, 1, 3, false, 16, false},
    {Action::StartTransport, 3, 3, false, 0, false},
    {Action::PauseTransport, 3, 3, false, 0, false},
    {Action::OpenFilter, 6, 3, true, 0, false},
    {Action::CycleInputMonitoring, 9, 1, false, 1, false},
    {Action::OpenNoteShift, 9, 2, false, 16, false},
    {Action::CancelCopy, 27, 3, false, 0, false},
    {Action::ClearPage, 54, 3, false, 16, true},
    {Action::ClearPage, 56, 3, false, 0, false},
    {Action::CancelCopy, 273, 3, false, 0, false},
  },
  {
    {Action::ToggleFullMute, 4, 3, false, 0, false},
    {Action::Generate, 13, 3, false, 0, false},
    {Action::UndoGeneration, 14, 3, false, 0, false},
  },
  10, 3
};
} // namespace toern_grid
