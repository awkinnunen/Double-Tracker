// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
namespace dt {
// Allocate once during construction, never from run(), reset or bypass.
std::uint32_t nextVoiceSeed() noexcept;
}
