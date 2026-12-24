#include "giver.hpp"
#include "gameplay/natives.hpp"

#include <vise_game.hpp>

#include <cstdio>

namespace fast::loadout {

using vise::game::NativeInvoker;
using namespace vise::natives;

ToolResult Giver::finish(ToolResult result) noexcept
{
    phase = Phase::idle;
    length = 0;
    head = 0;
    granted = 0;
    failed = 0;
    tries = 0;
    started = 0;
    next_at = 0;
    return result;
}

unsigned Giver::progress() const noexcept
{
    switch (phase) {
    case Phase::granting: return length ? static_cast<unsigned>(head) * 80 / length : 0;
    case Phase::verifying: return 90;
    default: return 0;
    }
}

bool Giver::give(vise::Host host, const Pending& pending) noexcept
{
    const NativeInvoker game(host);
    const auto player = vise::game::Player::local(game).ped_handle();
    if (!available(game, player)) {
        host.log(VISE_LOG_WARN, "2Fast: give skipped, no player");
        return false;
    }
    const auto* entry = kind == Kind::weapon ? catalog::weapon(pending.entry) : catalog::item(pending.entry);
    if (!entry) {
        host.log(VISE_LOG_WARN, "2Fast: give skipped, unknown entry");
        return false;
    }
    if (entry->hash == 0) {
        char message[96];
        std::snprintf(message, sizeof(message), "2Fast: give skipped, %.*s has zero hash",
                      static_cast<int>(entry->name.size()), entry->name.data());
        host.log(VISE_LOG_WARN, message);
        return false;
    }
    {
        char begin[160];
        std::snprintf(begin, sizeof(begin), "2Fast: giving %.*s hash 0x%08X layout %u",
                      static_cast<int>(entry->name.size()), entry->name.data(), entry->hash,
                      static_cast<unsigned>(layout));
        host.log(VISE_LOG_INFO, begin);
    }
    bool ok = false;
    if (kind == Kind::weapon) {
        // GTA VI 1.0.2.1 ground truth (decompiled scripts + natives_vi.json):
        // WEAPON::SET_CURRENT_PED_WEAPON(Ped, Hash weaponHash, BOOL equipNow, int attachPoint,
        //                                BOOL arg4, BOOL arg5, int command) -> void.
        // Hash-based, no Guid/pointer deref, and the canonical give path the game itself uses
        // (1860 call sites). GIVE_LOADOUT_TO_PED expects a *loadout* hash plus a type hash and
        // returns a handle; feeding it a raw weapon hash with zeroed type made it deref junk.
        const vise::game::Weapon weapons(game);
        ok = weapons.equip(player, entry->hash);
        if (ok) {
            weapons.refill_current_ammo(player);
        }
    } else {
        switch (layout) {
        case 1:
            ok = game.invoke_void(WEAPON::_GIVE_WEAPON_TO_PED_WITH_OPTIONS, player, entry->hash, std::uint32_t{0},
                                  std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0},
                                  std::uint32_t{0}, std::uint32_t{0}, std::int32_t{0});
            break;
        case 2:
            ok = game.invoke_void(WEAPON::_GIVE_WEAPON_TO_PED_WITH_OPTIONS, player, std::uint32_t{0}, entry->hash,
                                  std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0},
                                  std::uint32_t{0}, std::uint32_t{0}, std::int32_t{1});
            break;
        default:
            ok = game.invoke_void(WEAPON::_GIVE_WEAPON_TO_PED_WITH_OPTIONS, player, entry->hash, std::uint32_t{0},
                                  std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0}, std::uint32_t{0},
                                  std::uint32_t{0}, std::uint32_t{0}, std::int32_t{1});
            break;
        }
    }
    host.log(ok ? VISE_LOG_INFO : VISE_LOG_WARN,
             ok ? "2Fast: give accepted by game" : "2Fast: give rejected by game");
    return ok;
}

bool Giver::confirmed(vise::Host host, const Pending& pending) noexcept
{
    const NativeInvoker game(host);
    const auto player = vise::game::Player::local(game).ped_handle();
    if (!available(game, player))
        return false;
    if (kind == Kind::weapon) {
        const auto* entry = catalog::weapon(pending.entry);
        if (!entry || entry->hash == 0)
            return false;
        const auto has = game.try_call<bool>(WEAPON::HAS_PED_GOT_WEAPON, player, entry->hash, std::int32_t{0}, false);
        return has.has_value() && *has;
    }
    const auto* entry = catalog::item(pending.entry);
    if (!entry || entry->hash == 0)
        return false;
    const auto inv = game.try_call<std::int32_t>(INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED, player);
    if (!inv || *inv <= 0)
        return false;
    const auto count =
        game.try_call<std::int32_t>(INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID, *inv, entry->hash, false);
    return count.has_value() && *count > 0;
}

ToolResult Giver::request(vise::Host host, Tool tool, int index, std::uint64_t now) noexcept
{
    if (busy())
        return ToolResult::giving;

    const NativeInvoker game(host);
    const auto player = vise::game::Player::local(game).ped_handle();
    if (!available(game, player))
        return ToolResult::no_player;

    const bool items = tool == Tool::give_item || tool == Tool::give_all_items;
    const bool batch = tool == Tool::give_all_weapons || tool == Tool::give_all_items;
    kind = items ? Kind::item : Kind::weapon;

    std::uint16_t first = 0;
    std::uint16_t count = 0;
    if (items) {
        const auto groups = catalog::item_groups();
        if (batch) {
            if (index < 0 || static_cast<std::size_t>(index) >= groups.size())
                return ToolResult::give_failed;
            first = groups[index].first;
            count = groups[index].count;
        } else {
            if (!catalog::item(static_cast<std::uint16_t>(index)))
                return ToolResult::give_failed;
            first = static_cast<std::uint16_t>(index);
            count = 1;
        }
        layout = item_layout;
    } else {
        const auto groups = catalog::weapon_groups();
        if (batch) {
            if (index < 0 || static_cast<std::size_t>(index) >= groups.size())
                return ToolResult::give_failed;
            first = groups[index].first;
            count = groups[index].count;
        } else {
            if (!catalog::weapon(static_cast<std::uint16_t>(index)))
                return ToolResult::give_failed;
            first = static_cast<std::uint16_t>(index);
            count = 1;
        }
        layout = weapon_layout;
    }

    length = 0;
    head = 0;
    granted = 0;
    failed = 0;
    tries = 0;
    for (std::uint16_t offset = 0; offset < count && length < static_cast<std::uint8_t>(max_pending); ++offset) {
        const std::uint16_t entry = static_cast<std::uint16_t>(first + offset);
        if (!items) {
            const auto* weapon = catalog::weapon(entry);
            if (!weapon)
                continue;
            const auto valid = game.try_call<bool>(WEAPON::IS_WEAPON_VALID, weapon->hash);
            if (!valid || !*valid)
                continue;
        }
        queue[length] = Pending{entry, false};
        ++length;
    }
    if (!length)
        return ToolResult::give_failed;

    {
        char message[96];
        std::snprintf(message, sizeof(message), "2Fast: queueing %u %s, layout %u", length,
                      items ? "items" : "weapons", static_cast<unsigned>(layout));
        host.log(VISE_LOG_INFO, message);
    }

    phase = Phase::granting;
    started = now;
    next_at = now;
    return ToolResult::giving;
}

ToolResult Giver::update(vise::Host host, std::uint64_t now) noexcept
{
    if (phase == Phase::idle)
        return ToolResult::none;
    if (phase == Phase::granting) {
        if (now < next_at)
            return ToolResult::none;
        while (head < length && now >= next_at) {
            if (give(host, queue[head]))
                ++granted;
            else
                ++failed;
            ++head;
            next_at = now + stagger;
        }
        if (head >= length) {
            if (!granted && failed) {
                host.log(VISE_LOG_WARN, "2Fast: give rejected, nothing accepted");
                return finish(ToolResult::unavailable);
            }
            char message[64];
            std::snprintf(message, sizeof(message), "2Fast: granted %u, rejected %u, verifying", granted, failed);
            host.log(VISE_LOG_INFO, message);
            phase = Phase::verifying;
            started = now;
        }
        return ToolResult::none;
    }
    if (now < started + verify_delay)
        return ToolResult::none;

    int confirmed_count = 0;
    for (std::uint8_t index = 0; index < length; ++index) {
        queue[index].confirmed = confirmed(host, queue[index]);
        if (queue[index].confirmed)
            ++confirmed_count;
    }
    if (confirmed_count == static_cast<int>(length)) {
        if (kind == Kind::weapon)
            weapon_layout = layout;
        else
            item_layout = layout;
        host.log(VISE_LOG_INFO, "2Fast: give finished, confirmed");
        return finish(ToolResult::given);
    }
    if (tries + 1 < layouts) {
        ++tries;
        layout = static_cast<std::uint8_t>((layout + 1) % layouts);
        std::uint8_t keep = 0;
        for (std::uint8_t index = 0; index < length; ++index) {
            if (!queue[index].confirmed)
                queue[keep++] = queue[index];
        }
        length = keep;
        head = 0;
        granted = 0;
        failed = 0;
        phase = Phase::granting;
        next_at = now;
        char message[64];
        std::snprintf(message, sizeof(message), "2Fast: only %u confirmed, retrying layout %u", confirmed_count,
                      static_cast<unsigned>(layout));
        host.log(VISE_LOG_INFO, message);
        return ToolResult::none;
    }
    host.log(VISE_LOG_WARN,
             confirmed_count > 0 ? "2Fast: give finished, unconfirmed" : "2Fast: give finished, failed");
    return finish(confirmed_count > 0 ? ToolResult::unconfirmed : ToolResult::give_failed);
}

}