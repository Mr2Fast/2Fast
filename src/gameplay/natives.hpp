#pragma once

#include <vise_game.hpp>

#include <cmath>
#include <cstdint>
#include <optional>

namespace fast {

template <typename... Args>
std::optional<int> read_int(vise::game::NativeInvoker game, std::uint64_t hash, Args... args) noexcept
{
    vise::NativeCall call;
    if (!(vise::game::NativeInvoker::push_arg(call, args) && ...) || !game.call_raw(hash, call) ||
        !call.ctx.return_count)
        return std::nullopt;
    return call.return_i32();
}

template <typename... Args>
std::optional<std::uint64_t> read_u64(vise::game::NativeInvoker game, std::uint64_t hash, Args... args) noexcept
{
    vise::NativeCall call;
    if (!(vise::game::NativeInvoker::push_arg(call, args) && ...) || !game.call_raw(hash, call) ||
        !call.ctx.return_count)
        return std::nullopt;
    return call.return_u64();
}

template <typename... Args>
std::optional<float> read_float(vise::game::NativeInvoker game, std::uint64_t hash, Args... args) noexcept
{
    vise::NativeCall call;
    if (!(vise::game::NativeInvoker::push_arg(call, args) && ...) || !game.call_raw(hash, call) ||
        !call.ctx.return_count || !std::isfinite(call.return_f32()))
        return std::nullopt;
    return call.return_f32();
}

template <typename... Args>
std::optional<vise::Vec3> read_vec3(vise::game::NativeInvoker game, std::uint64_t hash, Args... args) noexcept
{
    vise::NativeCall call;
    if (!(vise::game::NativeInvoker::push_arg(call, args) && ...) || !game.call_raw(hash, call) ||
        call.ctx.return_count < 2)
        return std::nullopt;
    const auto value = call.return_vec3();
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
        return std::nullopt;
    return value;
}

inline bool available(vise::game::NativeInvoker game, vise::NativeHandle entity) noexcept
{
    return entity.valid() && game.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, entity)
           && read_int(game, vise::natives::ENTITY::IS_ENTITY_DEAD, entity) == 0;
}

}
