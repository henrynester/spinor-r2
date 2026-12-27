#pragma once

#include <cstdint>

constexpr uint32_t kClockFrequency = 148'000'000;
constexpr uint32_t kPwmFrequency = 30'000;
constexpr float kPwmFrequencyFloat = static_cast<float>(kPwmFrequency);
constexpr float kPwmPeriod = 1.0f / kPwmFrequencyFloat;