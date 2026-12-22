#include "gameplay/online/players.hpp"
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
    return 0;
}