// Declarations for the Sunshine-side OJD adapter.
//
// Kept separate from src/sunshine_adapter.cpp so Sunshine's input backend can
// call these without including Sunshine headers itself. The definitions live in
// the adapter TU, which does include src/platform/common.h.
#pragma once

#include <cstdint>
#include <functional>

// Forward declaration keeps this header usable from Sunshine's backend.
namespace platf {
struct gamepad_state_t;
}

namespace nexus::ojd {
struct RumbleCommand;
}

namespace nexus::ojd::sunshine {

/// Callback invoked when OJD reports rumble for a pad.
using RumbleHandler = std::function<void(const RumbleCommand &)>;

/// Allocate a virtual pad in `slot`. Returns 0 on success, -1 when the backend
/// is unavailable or the slot is out of range.
/// @param slot Sunshine's global gamepad slot.
/// @param rumble_handler Route for feedback to this pad's Sunshine client.
int alloc_gamepad(int slot, RumbleHandler rumble_handler);

/// Release the virtual pad in `slot`. Safe to call for a slot with no pad.
void free_gamepad(int slot);

/// Rebind the feedback destination for an allocated OJD pad.
/// @param slot Sunshine's global gamepad slot.
/// @param rumble_handler Route for feedback to the newly bound client.
/// @return `true` when `slot` belongs to OJD and was rebound.
bool rebind_gamepad(int slot, RumbleHandler rumble_handler);

/// Submit a gamepad state. Returns true when the OJD backend handled it, false
/// when the caller should fall back to libvirtualhid.
bool submit_gamepad(int slot, const platf::gamepad_state_t &state);

}  // namespace nexus::ojd::sunshine
