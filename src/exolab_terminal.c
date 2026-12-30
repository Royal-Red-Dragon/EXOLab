#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "hellforge_mod.h"
#include "core/ml_settings_rules.h"
extern unsigned exolab_compact_layout(void);

/* The Archive's tested rear hangar spot. The stock kiosk faces the walkway at 180 degrees. */
static const float kiosk_x = -5.402f;
static const float kiosk_y = -4.546f;
static const float kiosk_z = 19.981f;
/* Positive X is to the player's right when approaching the row from the walkway. */
enum { kiosk_count = 4 };
static const float kiosk_offsets[kiosk_count] = {-2.0f, -1.0f, 0.0f, 1.0f};
static const char kiosk_resource[] = "content/env_ship/props/hangar_terminal_stand_01";
static const char glb_kiosk[] = "somethinglurks/terminal_glb_probe/artwork_unit";
static const char glb_package[] = "somethinglurks/terminal_glb_probe/artwork_unit_assets";
static const char artwork_package[] = "somethinglurks/terminal_glb_probe/artwork_assets";
static const char screen_material[] = "somethinglurks/terminal_glb_probe/screen_material";
static const char screen_texture[] = "somethinglurks/terminal_glb_probe/screen_texture";
extern int exolab_menu_is_open(void);
extern int exolab_pad_key(unsigned);
extern int exolab_open_menu(HfMod* mod);

static HfFn_MainWorld main_world;
static HfFn_WorldSpawnUnit spawn_unit;
static HfFn_CanGetResource can_get_resource;
static HfFn_UnitFromHandle unit_from_handle;
static HfFn_UnitSetUnitVisibility set_unit_visibility;
static unsigned game_loaded;
static unsigned prompt_position;
static int prompt_screen;
static void* ship_world;
static void* kiosk_world;
static struct {
    uint32_t stock;
    uint32_t display;
} kiosks[kiosk_count];
static int spawn_attempted;
static int package_requested;
static int artwork_requested;
static int visibility_checked;
static float settle_time;
static float retry_wait;
static int e_was_down;
static int reported_prompt;

static HfFn_UnitSetUnitVisibility bind_visibility_fallback(HfMod* mod)
{
    /* The 25480438 SDK documents this Lua binding target. The release loader omits its name.
       Match the live function entry observed in the 25480438 process before using the RVA. */
    static const unsigned char expected[] = {
        0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20,
        0x41, 0x0f, 0xb6, 0xf0, 0x8b, 0xfa, 0x8b, 0xd9, 0xe8, 0x24, 0x82, 0xe9, 0xff, 0x4c, 0x8b, 0x50,
        0x18, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xf0, 0x41, 0x0f, 0xc1, 0x82, 0x38, 0x00, 0x17, 0x00,
    };
    HMODULE game = GetModuleHandleW(L"helldivers2.exe");
    if (!game) return NULL;
    const uintptr_t entry = (uintptr_t)game + 0x205680u;
    unsigned char actual[sizeof expected];
    if (HF_API(mod)->read(entry, actual, sizeof actual) || memcmp(actual, expected, sizeof actual)) return NULL;
    HF_API(mod)->log(mod, "Bound stock kiosk visibility using the verified 25480438 function entry.");
    return (HfFn_UnitSetUnitVisibility)entry;
}

static void game_ready(HfMod* mod, HfEvent event, void* user)
{
    (void)event;
    (void)user;
    const HfApi* api = HF_API(mod);
    main_world = hf_fn_MainWorld(mod);
    spawn_unit = hf_fn_WorldSpawnUnit(mod);
    can_get_resource = hf_fn_CanGetResource(mod);
    unit_from_handle = hf_fn_UnitFromHandle(mod);
    set_unit_visibility = hf_fn_UnitSetUnitVisibility(mod);
    if (!main_world || !spawn_unit || !can_get_resource || !unit_from_handle) {
        api->log(mod, "Terminal disabled: SDK mappings MainWorld=%d WorldSpawnUnit=%d CanGetResource=%d UnitFromHandle=%d",
            main_world != NULL, spawn_unit != NULL, can_get_resource != NULL, unit_from_handle != NULL);
        return;
    }
    api->screen_show(mod, prompt_screen, 1);
    __atomic_store_n(&game_loaded, 1u, __ATOMIC_RELEASE);
    api->log(mod, "EXOLab ship terminals ready. Loader visibility mapping: %s.", set_unit_visibility ? "available" : "unavailable");
}

static uint32_t spawn_kiosk_unit(const HfApi* api, void* world, uint64_t resource, const float* pose)
{
    const uint64_t name = 0;
    void* unit = spawn_unit(world, &resource, &name, pose, 0, 0, 1, 0);
    /* WorldSpawnUnit returns a unit object. The SDK documents its handle at +0x08. */
    uint32_t handle = 0;
    if (!unit || api->read((uintptr_t)unit + 0x08u, &handle, sizeof handle) || !handle || unit_from_handle(handle) != unit) return 0;
    return handle;
}

static void spawn_station(HfMod* mod, void* world, unsigned index, uint64_t stock_resource, uint64_t display_resource)
{
    const HfApi* api = HF_API(mod);
    const float x = kiosk_x + kiosk_offsets[index];
    _Alignas(16) const float pose[16] = {
        -1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, -1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        x, kiosk_y, kiosk_z, 1.0f,
    };
    const uint32_t stock = spawn_kiosk_unit(api, world, stock_resource, pose);
    if (!stock) {
        api->log(mod, "Console %u: stock kiosk spawn did not yield a live unit.", index + 1);
        return;
    }
    kiosks[index].stock = stock;
    if (display_resource) {
        const uint32_t display = spawn_kiosk_unit(api, world, display_resource, pose);
        if (display) {
            kiosks[index].display = display;
            set_unit_visibility(stock, 0, 1);
            api->log(mod, "Console %u at X %.3f: GLB %u spawned; stock collider %u queued to hide.",
                index + 1, (double)x, display, stock);
            return;
        }
        api->log(mod, "Console %u: GLB kiosk unavailable after spawn. Leaving the stock kiosk visible.", index + 1);
    }
    api->log(mod, "Console %u at X %.3f: stock kiosk %u spawned.", index + 1, (double)x, stock);
}

static void spawn_kiosks(HfMod* mod, void* world, float dt)
{
    const HfApi* api = HF_API(mod);
    settle_time += dt;
    retry_wait -= dt;
    if (settle_time < 3.0f || retry_wait > 0.0f) return;

    const uint64_t type = api->resource_hash("unit");
    const uint64_t stock_resource = api->resource_hash(kiosk_resource);
    retry_wait = 1.0f;
    if (!can_get_resource(type, stock_resource)) {
        if (settle_time < 15.0f) return;
        spawn_attempted = 1;
        api->log(mod, "No kiosk spawned: stock unit was not resident (%s, %016llx).",
            kiosk_resource, (unsigned long long)stock_resource);
        return;
    }
    if (!set_unit_visibility && !visibility_checked) {
        visibility_checked = 1;
        set_unit_visibility = bind_visibility_fallback(mod);
    }

    const uint64_t material_type = api->resource_hash("material");
    const int materials_ready = can_get_resource(material_type, UINT64_C(0x4a68a658847beed0)) &&
        can_get_resource(material_type, UINT64_C(0xaa43784ff664c0f5));
    if (set_unit_visibility && !materials_ready && settle_time < 15.0f) return;

    const uint64_t model_resource = api->resource_hash(glb_kiosk);
    int artwork_status = 0;
    int package_status = 0;
    if (set_unit_visibility && materials_ready) {
        if (!artwork_requested) {
            artwork_requested = 1;
            api->log(mod, "Requesting the private EXOLab screen material and texture.");
        }
        artwork_status = api->load_package(mod, api->resource_hash(artwork_package));
        if (artwork_status == HF_PACKAGE_RESIDENT && can_get_resource(material_type, api->resource_hash(screen_material)) &&
            can_get_resource(api->resource_hash("texture"), api->resource_hash(screen_texture))) {
            if (!package_requested) {
                package_requested = 1;
                api->log(mod, "Private screen material and texture are resident. Requesting the GLB kiosk package.");
            }
            package_status = api->load_package(mod, api->resource_hash(glb_package));
        }
    }
    const int use_glb = package_status == HF_PACKAGE_RESIDENT && can_get_resource(type, model_resource);
    if (!use_glb && artwork_status && settle_time < 20.0f) return;
    if (!use_glb) api->log(mod, "Using the stock kiosk (visibility: %d, stock materials: %d, artwork package: %d, GLB package: %d).",
        set_unit_visibility != NULL, materials_ready, artwork_status, package_status);

    spawn_attempted = 1;
    kiosk_world = world;
    const unsigned first = ml_first_station(exolab_compact_layout(), kiosk_count);
    api->log(mod, "EXOLAB TERMINALS: spawning %u station(s), first console %u", kiosk_count-first, first+1);
    for (unsigned i = first; i < kiosk_count; ++i) spawn_station(mod, world, i, stock_resource, use_glb ? model_resource : 0);
}

static HWND focused_game_window(void)
{
    HWND window = GetForegroundWindow();
    DWORD pid = 0;
    if (!window || !GetWindowThreadProcessId(window, &pid) || pid != GetCurrentProcessId()) return NULL;
    CURSORINFO cursor = {.cbSize = sizeof cursor};
    if (!GetCursorInfo(&cursor) || (cursor.flags & CURSOR_SHOWING)) return NULL;
    return window;
}

/* Offsets from the screen centre in the overlay's 1080-high drawing space. */
static unsigned position_prompt(const HfApi* api, void* world, unsigned* station)
{
    float view[16];
    /* MainWorld documents its last render pose here. Y is forward and Z is up. */
    if (api->read((uintptr_t)world + 0x230920u, view, sizeof view) || view[15] != 1.0f) return 0;
    for (unsigned i = 0; i < 3; ++i) {
        const float* axis = view + i * 4;
        float length = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
        if (!(length > 0.95f && length < 1.05f)) return 0;
    }

    const float front_distance = (kiosk_y - 0.35f) - view[13];
    const float height = view[14] - kiosk_z;
    if (!(front_distance > 0.0f && height > -0.4f && height < 3.8f)) return 0;
    const float dy = kiosk_y - view[13];
    const float dz = 1.2f - height;
    float best_alignment = 0.36f;
    unsigned position = 0;
    for (unsigned i = 0; i < kiosk_count; ++i) {
        if (!kiosks[i].stock) continue;
        const float dx = (kiosk_x + kiosk_offsets[i]) - view[12];
        if (!(dx > -1.55f && dx < 1.55f && dx * dx + front_distance * front_distance < 3.2f * 3.2f)) continue;
        const float depth = dx * view[4] + dy * view[5] + dz * view[6];
        if (!(depth > 0.25f)) continue;
        const float alignment = depth * depth / (dx * dx + dy * dy + dz * dz);
        if (!(alignment > best_alignment)) continue;
        /* Approximate the gameplay lens, as in the single-console build. */
        const float scale = 0.714f * 1080.0f / depth;
        const float x = scale * (dx * view[0] + dy * view[1] + dz * view[2]);
        const float y = -scale * (dx * view[8] + dy * view[9] + dz * view[10]);
        if (!(x > -2048.0f && x < 2048.0f && y > -415.0f && y < 465.0f)) continue;
        position = ((unsigned)(2048 + (int)x) << 16) | (unsigned)(2048 + (int)y);
        best_alignment = alignment;
        *station = i + 1;
    }
    return position;
}

static void terminal_tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!__atomic_load_n(&game_loaded, __ATOMIC_ACQUIRE)) return;
    const HfApi* api = HF_API(mod);
    if (api->game_state(mod) != HF_STATE_SHIP) {
        __atomic_store_n(&prompt_position, 0u, __ATOMIC_RELAXED);
        ship_world = NULL;
        e_was_down = 1;
        return;
    }

    void* world = main_world();
    if (world != ship_world) {
        ship_world = world;
        settle_time = 0;
        retry_wait = 0;
        spawn_attempted = 0;
        package_requested = 0;
        artwork_requested = 0;
        visibility_checked = 0;
        reported_prompt = 0;
    }

    /* The engine owns both props with their world. Keep tracking their handles across state changes,
       so returning to a still-live ship world cannot create duplicates. */
    int have_kiosks = 0;
    for (unsigned i = 0; i < kiosk_count; ++i) {
        if (kiosks[i].stock && !unit_from_handle(kiosks[i].stock)) kiosks[i].stock = 0;
        if (kiosks[i].display && !unit_from_handle(kiosks[i].display)) {
            kiosks[i].display = 0;
            if (kiosks[i].stock && kiosk_world == world) {
                set_unit_visibility(kiosks[i].stock, 1, 1);
                api->log(mod, "Console %u: GLB unit disappeared. Restoring the stock kiosk's visibility.", i + 1);
            }
        }
        have_kiosks |= kiosks[i].stock || kiosks[i].display;
    }
    if (world && !have_kiosks && !spawn_attempted && dt > 0.0f && dt < 1.0f) spawn_kiosks(mod, world, dt);

    unsigned position = 0;
    unsigned station = 0;
    HWND window = NULL;
    if (world && world == kiosk_world && !exolab_menu_is_open()) {
        position = position_prompt(api, world, &station);
        if (position) window = focused_game_window();
    }
    __atomic_store_n(&prompt_position, window ? position : 0u, __ATOMIC_RELAXED);
    const int e_down = (GetAsyncKeyState('E') & 0x8000) != 0 || exolab_pad_key('E');
    if (window && !reported_prompt) {
        reported_prompt = 1;
        api->log(mod, "Kiosk interaction prompt is active.");
    }
    if (window && e_down && !e_was_down && exolab_open_menu(mod)) {
        __atomic_store_n(&prompt_position, 0u, __ATOMIC_RELAXED);
        api->log(mod, "EXOLab opened from ship console %u.", station);
    }
    e_was_down = e_down;
}

static int draw_prompt(void* user, const HfDraw* draw, const HfInput* input, float dt)
{
    (void)user;
    (void)dt;
    if (input->closing) return 0;
    const unsigned position = __atomic_load_n(&prompt_position, __ATOMIC_RELAXED);
    if (!position || exolab_menu_is_open()) return 1;
    float x = draw->width * 0.5f + (float)((int)(position >> 16) - 2048);
    const float y = draw->height * 0.5f + (float)((int)(position & 0xffffu) - 2048);
    if (x < 98.0f) x = 98.0f;
    if (x > draw->width - 98.0f) x = draw->width - 98.0f;
    draw->rect(x - 93.0f, y - 17.0f, x + 93.0f, y + 17.0f, HF_RGBA(10, 15, 20, 230), HF_RGBA(224, 203, 108, 255), 1.0f);
    draw->text(x, y, "[E / A]  EXOLAB", 19.0f, HF_FACE_TITLE, HF_ALIGN_CENTRE, HF_RGBA(255, 239, 174, 255));
    return 1;
}

int exolab_terminal_init(const HfApi* api, HfMod* mod)
{
    if (api->version < 20 || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show ||
        !api->add_screen || !api->screen_show || !api->load_package) return 1;

    const HfScreen prompt = {.size = sizeof prompt, .name = "EXOLab terminal prompt", .draw = draw_prompt};
    prompt_screen = api->add_screen(mod, &prompt);
    if (!prompt_screen) return 1;
    if (hf_on_game_thread(mod, terminal_tick, NULL)) return 1;
    return hf_on_game_loaded(mod, game_ready, NULL);
}
