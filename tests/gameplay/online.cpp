#include "gameplay/online/players.hpp"
#include "gameplay/online/pools.hpp"
#include "world.hpp"

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

int main()
{
    using namespace fast;
    using namespace vise::natives;
    test::World world;
    vise_host_api_v1 api{};
    api.size = sizeof(api);
    api.abi_major = VISE_ABI_MAJOR;
    api.abi_minor = VISE_ABI_MINOR;
    api.ctx = &world;
    api.query_capability = [](void*, vise_str_view_t name, int32_t* present) {
        *present = vise::view(name) == "natives";
        return VISE_OK;
    };
    api.invoke_native = [](void* ctx, uint64_t hash, vise_native_ctx_v1* call) {
        return static_cast<test::World*>(ctx)->invoke(hash, *call);
    };
    const vise::Host host(&api);

    // Official signed-online flag set, but no network slots enumerated.
    world.online_signed = true;
    world.online_slots = 0;
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(state.signed_in);
        CHECK(state.count == 0);
        CHECK(state.diag_signed == 1);
        CHECK(state.diag_valid == 0);
    }

    // sixm-style: the official flag stays false, but two network slots are live.
    // poll must still surface them and treat the session as online.
    world.online_signed = false;
    world.online_slots = 2;
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(state.signed_in);
        CHECK(state.count == 2);
        CHECK(state.diag_signed == 0);
        CHECK(state.diag_valid == 2);
        CHECK(state.indices[0] == 0);
        CHECK(state.indices[1] == 1);
    }

    // Story mode: no flag and no slots.
    world.online_signed = false;
    world.online_slots = 0;
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(!state.signed_in);
        CHECK(state.count == 0);
        CHECK(state.diag_signed == 0);
        CHECK(state.diag_valid == 0);
    }

    // FasterMP loaded but nobody in the session yet: module detection proves
    // the session exists even with zero official slots and zero pool peds.
    online::pools::seams.loaded = +[]() noexcept { return true; };
    online::pools::seams.walk = +[](vise::NativeHandle*, unsigned, unsigned& found) noexcept {
        found = 0;
        return true;
    };
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(state.fastermp);
        CHECK(!state.signed_in);
        CHECK(state.count == 0);
        CHECK(state.diag_pool == 0);
        CHECK(state.diag_puppets == 0);
    }

    // FasterMP stand-ins: the pool holds four entities. One is our own ped
    // (excluded), one carries a foreign model (rejected), and two look like
    // players: one with the local model, one with the sixm fallback model.
    world.player_model = 0x1111;
    world.peds = {0x11, 0x22, 0x33, 42};
    world.ped_models = {{0x11, 0x1111}, {0x22, 0x2222}, {0x33, 0xfbf1daed1545b75d}};
    online::pools::seams.walk = +[](vise::NativeHandle* out, unsigned capacity, unsigned& found) noexcept {
        const vise::NativeHandle guids[] = {{0x11, 0}, {0x22, 0}, {0x33, 0}, {42, 0x1234}};
        unsigned n = 0;
        for (unsigned i = 0; i < 4 && n < capacity; ++i)
            out[n++] = guids[i];
        found = 4;
        return true;
    };
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(state.fastermp);
        CHECK(state.signed_in);
        CHECK(state.count == 2);
        CHECK(state.puppets[0] && state.puppets[1]);
        CHECK(state.indices[0] == 0 && state.indices[1] == 0);
        CHECK(state.diag_pool == 4);
        CHECK(state.diag_puppets == 2);
    }

    // Remote stand-ins on their own models: pass one matches neither the local
    // model nor the fallback, so pass two must still surface them.
    world.player_model = 0x1111;
    world.peds = {0x11, 0x22};
    world.ped_models = {{0x11, 0xaaaa}, {0x22, 0xbbbb}};
    online::pools::seams.walk = +[](vise::NativeHandle* out, unsigned capacity, unsigned& found) noexcept {
        const vise::NativeHandle guids[] = {{0x11, 0}, {0x22, 0}};
        unsigned n = 0;
        for (unsigned i = 0; i < 2 && n < capacity; ++i)
            out[n++] = guids[i];
        found = 2;
        return true;
    };
    {
        online::State state;
        const vise::game::NativeInvoker game(host);
        online::poll(game, state);
        CHECK(state.checked);
        CHECK(state.fastermp);
        CHECK(state.signed_in);
        CHECK(state.count == 2);
        CHECK(state.puppets[0] && state.puppets[1]);
        CHECK(state.diag_pool == 2);
        CHECK(state.diag_puppets == 2);
    }

    online::pools::seams = online::pools::TestSeams{};
    return 0;
}