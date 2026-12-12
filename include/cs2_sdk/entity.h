#pragma once

#include <engine2/isource2server.h>
#include <entityhandle.h>
#include <cstdint>

namespace cs2_sdk::entity {
inline constexpr int kPlayerSlots = 64;

inline int EntityIndex(uint32_t handle) { return handle ? CEntityHandle(handle).GetEntryIndex() : -1; }

inline int ControllerSlotFromIndex(int index) { return index >= 1 && index <= kPlayerSlots ? index - 1 : -1; }

inline int ControllerSlot(uint32_t handle) { return ControllerSlotFromIndex(EntityIndex(handle)); }

// Returns the full live handle, including the serial number, or zero on failure.
inline uint32_t ResolveController(ISource2Server* server, int slot, Entity2Networkable_t& controller)
{
    if (!server || slot < 0 || slot >= kPlayerSlots || !server->GetEntity2Networkable(CEntityIndex(slot + 1), &controller) ||
        !controller.m_pEntity)
        return 0;
    const auto handle = controller.m_pEntity->GetRefEHandle().ToInt();
    return ControllerSlot(handle) == slot ? handle : 0;
}
} // namespace cs2_sdk::entity
