#pragma once
#include "loader/guest_memory.hpp"
#include "loader/experiment.hpp"
#include <vector>
QJsonObject executeUnicorn(const std::vector<GuestSegment>& memory, quint64 entry, quint64 stack,
                           ExperimentLimits limits);
