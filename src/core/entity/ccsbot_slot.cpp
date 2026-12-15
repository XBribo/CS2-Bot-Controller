#include "ccsbot_slot.h"
#include "core/interfaces.h"
#include <cs2_sdk/entity.h>
#include <cs2_sdk/memory.h>
#include "offsets.h"

#include <cstdint>
#include <cstring>

namespace tg = cs2bc::offsets;

namespace cs2bc {

namespace entity = cs2_sdk::entity;

namespace {
// Rejects low addresses and overflow.
uintptr_t FieldAddress(const void* base, int offset, size_t size)
{
    if (!base || offset < 0 || size == 0) return 0;
    const auto baseAddress = reinterpret_cast<uintptr_t>(base);
    const auto address = baseAddress + static_cast<uintptr_t>(offset);
    if (address < 0x10000U || address < baseAddress || address + size < address) return 0;
    return address;
}
} // namespace

bool TryReadMemory(const void* base, int offset, void* out, size_t size)
{
    const auto address = FieldAddress(base, offset, size);
    if (!address || !out) return false;

#ifdef _WIN32
    return cs2_sdk::memory::ReadBytes(reinterpret_cast<const void*>(address), out, size);
#else
    std::memcpy(out, reinterpret_cast<const void*>(address), size);
    return true;
#endif
}

bool TryWriteMemory(void* base, int offset, const void* value, size_t size)
{
    const auto address = FieldAddress(base, offset, size);
    if (!address || !value) return false;

#ifdef _WIN32
    return cs2_sdk::memory::WriteBytes(reinterpret_cast<void*>(address), value, size);
#else
    std::memcpy(reinterpret_cast<void*>(address), value, size);
    return true;
#endif
}

bool TryReadMemoryGuarded(const void* base, int offset, void* out, size_t size)
{
    const auto address = FieldAddress(base, offset, size);
    return address && out && cs2_sdk::memory::ReadBytes(reinterpret_cast<const void*>(address), out, size);
}

bool TryWriteMemoryGuarded(void* base, int offset, const void* value, size_t size)
{
    const auto address = FieldAddress(base, offset, size);
    return address && value && cs2_sdk::memory::WriteBytes(reinterpret_cast<void*>(address), value, size);
}

const char* ResolvePlayerEntities(int slot, int pawnOffset, PlayerEntities& out)
{
    auto* server = interfaces::g_server;
    Entity2Networkable_t controller{};
    const auto controllerHandle = entity::ResolveController(server, slot, controller);
    if (!controllerHandle || !controller.m_pEntityInstance || !controller.m_pszCPPClassname ||
        std::strcmp(controller.m_pszCPPClassname, "CCSPlayerController") != 0)
        return "controller missing";

    uint32_t handle = 0;
    if (!GuardedRead(controller.m_pEntityInstance, pawnOffset, handle) || handle == 0xFFFFFFFEU) return "player pawn missing";
    const int index = entity::EntityIndex(handle);
    if (index <= 0) return "player pawn missing";

    Entity2Networkable_t pawn{};
    if (!server->GetEntity2Networkable(CEntityIndex(index), &pawn) || !pawn.m_pEntity || !pawn.m_pEntityInstance)
        return "pawn entity missing";
    if (pawn.m_pEntity->GetRefEHandle().ToInt() != handle) return "pawn handle mismatch";
    if (!pawn.m_pszCPPClassname || std::strcmp(pawn.m_pszCPPClassname, "CCSPlayerPawn") != 0) return "pawn class mismatch";
    out = { controller.m_pEntityInstance, pawn.m_pEntityInstance, controllerHandle, handle };
    return nullptr;
}

PawnControllerHandles ReadPawnControllerHandles(void* pawn)
{
    PawnControllerHandles out{};
    out.controllerIndex = -1;
    out.originalControllerIndex = -1;
    out.controllerSlot = -1;
    out.ownerSlot = -1;

    if (!pawn) return out;

    if (!GuardedRead(pawn, tg::g_pawnController, out.controllerHandle) ||
        !GuardedRead(pawn, tg::g_pawnOriginalController, out.originalControllerHandle))
        return out;
    out.controllerIndex = entity::EntityIndex(out.controllerHandle);
    out.originalControllerIndex = entity::EntityIndex(out.originalControllerHandle);
    out.controllerSlot = entity::ControllerSlotFromIndex(out.controllerIndex);
    out.ownerSlot = out.controllerSlot >= 0 ? out.controllerSlot : entity::ControllerSlotFromIndex(out.originalControllerIndex);
    return out;
}

void* ResolveSceneNode(void* entity)
{
    void* body = nullptr;
    void* node = nullptr;
    return GuardedRead(entity, tg::g_entBodyComponent, body) && GuardedRead(body, tg::g_bodySceneNode, node) ? node : nullptr;
}

void* ResolvePawnBot(void* pawn, uint32_t controllerHandle)
{
    const auto handles = ReadPawnControllerHandles(pawn);
    if (handles.controllerHandle != controllerHandle ||
        (handles.originalControllerIndex > 0 && handles.originalControllerHandle != controllerHandle))
        return nullptr;

    void* bot = nullptr;
    void* botPawn = nullptr;
    return GuardedRead(pawn, tg::g_pawnBot, bot) && GuardedRead(bot, tg::g_botPawn, botPawn) && botPawn == pawn ? bot : nullptr;
}

SlotResolution ResolveSlot(void* bot)
{
    SlotResolution out{ .pawn = nullptr, .pawnEntIndex = -1, .slot = -1 };
    if (!bot) return out;

    void* pawn = nullptr;
    if (!GuardedRead(bot, tg::g_botPawn, pawn)) return out;
    if (!pawn) return out;
    out.pawn = pawn;

    void* identity = nullptr;
    if (!GuardedRead(pawn, tg::g_entIdentity, identity)) return out;
    if (!identity) return out;

    uint32_t handle = 0;
    if (!GuardedRead(identity, tg::g_entIdentityEHandle, handle)) return out;
    out.pawnHandle = handle;
    out.pawnEntIndex = entity::EntityIndex(handle);
    if (out.pawnEntIndex <= 0) return out;

    out.slot = ReadPawnControllerHandles(pawn).ownerSlot;
    return out;
}

int CCSBotToSlot(void* bot) { return ResolveSlot(bot).slot; }

SlotResolution ResolveSlotFromBotOrContext(void* botOrContext)
{
    SlotResolution direct = ResolveSlot(botOrContext);
    if (direct.slot >= 0) return direct;

    void* bot = nullptr;
    if (!GuardedRead(botOrContext, 0x10, bot)) return direct;

    SlotResolution viaContext = ResolveSlot(bot);
    return viaContext.slot >= 0 ? viaContext : direct;
}

int CCSBotContextToSlot(void* botOrContext) { return ResolveSlotFromBotOrContext(botOrContext).slot; }

int ControllerSlotForPawn(void* pawn)
{
    if (!pawn) return -1;
    return ReadPawnControllerHandles(pawn).ownerSlot;
}

int ControllerToSlot(void* controller)
{
    if (!controller) return -1;
    void* identity = nullptr;
    if (!GuardedRead(controller, tg::g_entIdentity, identity)) return -1;
    if (!identity) return -1;
    uint32_t h = 0;
    if (!GuardedRead(identity, tg::g_entIdentityEHandle, h)) return -1;
    return entity::ControllerSlot(h);
}
} // namespace cs2bc
