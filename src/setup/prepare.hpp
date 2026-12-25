#pragma once

#include "starlet/disc/install.hpp"

namespace sunshine::setup {

// Super Mario Sunshine (USA), GMSE01 disc 0 revision 0. With a manifest, the extracted files must match it.
starlet::disc::Game supported_game(const starlet::disc::Manifest* manifest);

} // namespace sunshine::setup
