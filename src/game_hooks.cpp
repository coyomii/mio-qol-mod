#include "game_hooks.h"

#include "charm_texts.h"
#include "runtime.h"

#include <Windows.h>
#include <MinHook.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace MioQol::GameHooks {

namespace {

struct Vec3 {
    float x;
    float y;
    float z;
};
static_assert(sizeof(Vec3) == 12);

struct ImVec2 {
    float x;
    float y;
};
static_assert(sizeof(ImVec2) == 8);

struct ImDrawList;
struct ImFont;

template <typename T>
struct ImVectorPrefix {
    std::int32_t size;
    std::int32_t capacity;
    T* data;
};
static_assert(sizeof(ImVectorPrefix<void*>) == 16);

struct ImFontAtlasPrefix {
    std::array<std::byte, 0x48> beforeFonts;
    ImVectorPrefix<ImFont*> fonts;
};
static_assert(offsetof(ImFontAtlasPrefix, fonts) == 0x48);

struct ImGuiIOPrefix {
    std::array<std::byte, 0xA0> beforeFonts;
    ImFontAtlasPrefix* fonts;
};
static_assert(offsetof(ImGuiIOPrefix, fonts) == 0xA0);

struct ImGuiViewportPrefix {
    std::uint32_t id;
    std::uint32_t flags;
    ImVec2 position;
    ImVec2 size;
    ImVec2 workPosition;
    ImVec2 workSize;
    float dpiScale;
};
static_assert(offsetof(ImGuiViewportPrefix, workPosition) == 0x18);
static_assert(offsetof(ImGuiViewportPrefix, workSize) == 0x20);
static_assert(offsetof(ImGuiViewportPrefix, dpiScale) == 0x28);

using GameString = CharmTexts::StaticGameString;
static_assert(sizeof(GameString) == 16);

struct DamageInfo {
    void* node;
    GameString type;
    float damage;
    std::uint32_t flags;
};
static_assert(sizeof(DamageInfo) == 32);

struct Damage {
    float base;
    float upgrade;
    float modifier;
    float accumulatedPercent;
};
static_assert(sizeof(Damage) == 16);
static_assert(offsetof(Damage, modifier) == 0x08);

struct CombatHit {
    void* attackerNode;
    void* victimNode;
    std::uint32_t result;
    std::uint32_t kind;
    Vec3 direction;
    Vec3 location;
    void* hitAnchor;
    Damage damage;
    void* hitbox;
    void* hurtbox;
    std::array<std::byte, 16> hookSlash;
    std::uint8_t misc;
};
static_assert(sizeof(CombatHit) == 0x70);
static_assert(offsetof(CombatHit, damage) == 0x38);

struct CombatHitArray {
    std::uint32_t count;
    std::uint32_t capacity;
    CombatHit* data;
};
static_assert(sizeof(CombatHitArray) == 16);

struct FighterPrefix {
    std::uint32_t flags;
    std::uint32_t padding;
    void* root;
    void* node;
};
static_assert(offsetof(FighterPrefix, root) == 0x08);
static_assert(offsetof(FighterPrefix, node) == 0x10);

using GetMethodOffsetFn = std::uintptr_t (*)(const char* method);
using GetStaticVariableOffsetFn = std::uintptr_t (*)(const char* variable);
using GetVariableOffsetFn = std::uintptr_t (*)(const char* structure,
                                               const char* variable);

using TrinketSlotCostFn = int(__fastcall*)(const GameString& trinket);
using MioHasTrinketFn = bool(__fastcall*)(void* mio, const GameString& trinket);
using MioHasTrinketEquipedFn = bool(__fastcall*)(void* mio,
                                                 const GameString& trinket);
using RevealExploredFogFn = bool(__fastcall*)(void* game);
using OpenMenuFn = void(__fastcall*)(void* game, std::uint32_t kind);
using GetFontSizeFn = float(__fastcall*)();
using EquipTrinketFn = void(__fastcall*)(void* mio, const GameString& id);
using UnequipTrinketFn = void(__fastcall*)(void* mio, const GameString& id);
using MioHasTrinketSlowFn = bool(__fastcall*)(void* mio,
                                              const GameString& trinket);
using MapUpdateGameplayFn = void(__fastcall*)();
using TravelPreSimUpdateFn = void(__fastcall*)(void* travelMap, void* node);
using UpdateFastTravelsFn = void(__fastcall*)(void* game);
using LocaTryTranslateFn = GameString*(__fastcall*)(void* loca,
                                                    const GameString& key);
using LocaTranslateFn = GameString*(__fastcall*)(
    void* loca, GameString* result, const GameString& key,
    std::uint32_t language, const GameString& fallback);
using MioTakeDamageFn = void(__fastcall*)(void* mio, Vec3 hitDirection,
                                          const DamageInfo& info);
using MioTakePlatformDamageFn = void(__fastcall*)(void* mio, void* node,
                                                  std::int32_t deathType,
                                                  Vec3 position,
                                                  Vec3 direction);
using UpdateJumpFn = void(__fastcall*)(void* mio);
using UpdateChargeFn = void(__fastcall*)(void* mio);
using UpdateHookFn = void(__fastcall*)(void* mio);
using UpdateSpiderFn = void(__fastcall*)(void* mio);
using MioMovementFn = void(__fastcall*)(void* mio);
using MioTakePlatformDamageSimpleFn = void(__fastcall*)(void* mio, void* node);
using LootSpawnFn = void(__fastcall*)(
    const void* loot, Vec3 position, std::int32_t cloudSize,
    Vec3 coinDirection, std::uint32_t flags, const GameString& from);
using SpawnDeathCoinsFxFn = void*(__fastcall*)(
    void* fxSystem, Vec3 position, std::uint32_t count,
    std::int32_t cloudSize);
using PushCombatHitFn = CombatHit*(__fastcall*)(CombatHitArray* hits,
                                                const CombatHit* value);
using GetFighterFn = FighterPrefix*(__fastcall*)(void* combatSystem,
                                                  void* node);
using GetRealDamageDealerFn = FighterPrefix*(__fastcall*)(
    FighterPrefix* fighter);
using IsDescendantOfFn = bool(__fastcall*)(void* node, void* ancestor);
using ImGuiRenderFn = void (*)();
using GetForegroundDrawListFn = ImDrawList* (*)();
using GetMainViewportFn = ImGuiViewportPrefix* (*)();
using AddRectFilledFn = void(__fastcall*)(ImDrawList* drawList,
                                          const ImVec2& minimum,
                                          const ImVec2& maximum,
                                          std::uint32_t color, float rounding,
                                          int flags);
using AddTextFn = void(__fastcall*)(ImDrawList* drawList,
                                    const ImVec2& position,
                                    std::uint32_t color,
                                    const char* textBegin,
                                    const char* textEnd);
using AddTextWithFontFn = void(__fastcall*)(
    ImDrawList* drawList, const ImFont* font, float fontSize,
    const ImVec2& position, std::uint32_t color, const char* textBegin,
    const char* textEnd, float wrapWidth, const void* cpuFineClipRectangle);
using ImFontAtlasBuildFn = bool(__fastcall*)(ImFontAtlasPrefix* atlas);
using AddFontFromFileTtfFn = ImFont*(__fastcall*)(
    ImFontAtlasPrefix* atlas, const char* filename, float sizePixels,
    const void* fontConfig, const std::uint16_t* glyphRanges);
using GetChineseGlyphRangesFn = const std::uint16_t*(__fastcall*)(
    ImFontAtlasPrefix* atlas);
using GetImGuiIoFn = ImGuiIOPrefix* (*)();
using FindGlyphNoFallbackFn = const void*(__fastcall*)(
    const ImFont* font, std::uint16_t character);

TrinketSlotCostFn g_originalTrinketSlotCost = nullptr;
MioHasTrinketFn g_originalMioHasTrinket = nullptr;
MioHasTrinketEquipedFn g_originalMioHasTrinketEquiped = nullptr;
std::atomic_uint32_t g_hudQueryHits = 0;
std::atomic_uint32_t g_analyzerQueryHits = 0;
std::atomic_bool g_travelRequestPending{false};
std::uint32_t g_travelRequestFrames = 0;
int g_lastTravelState = -1;
TravelPreSimUpdateFn g_originalTravelPreSimUpdate = nullptr;
UpdateFastTravelsFn g_originalUpdateFastTravels = nullptr;
std::uint32_t g_fastTravelLogBudget = 8;
bool g_arrivalDestDropped = false;
std::uint8_t* g_travelArrivalLoad = nullptr;
std::uint8_t* g_travelArrivalCave = nullptr;
bool g_travelArrivalPatched = false;
std::array<std::uint8_t, 7> g_travelArrivalReplacement{};
std::uint32_t g_travelPreSimCalls = 0;
LocaTryTranslateFn g_originalLocaTryTranslate = nullptr;
LocaTranslateFn g_originalLocaTranslate = nullptr;
MioTakeDamageFn g_originalMioTakeDamage = nullptr;
MioTakePlatformDamageFn g_originalMioTakePlatformDamage = nullptr;
UpdateJumpFn g_originalUpdateJump = nullptr;
UpdateChargeFn g_originalUpdateCharge = nullptr;
UpdateHookFn g_originalUpdateHook = nullptr;
UpdateSpiderFn g_originalUpdateSpider = nullptr;
MioMovementFn g_originalMioMovement = nullptr;
MioTakePlatformDamageSimpleFn g_mioTakePlatformDamageSimple = nullptr;
LootSpawnFn g_originalLootSpawn = nullptr;
SpawnDeathCoinsFxFn g_originalSpawnDeathCoinsFx = nullptr;
PushCombatHitFn g_originalPushCombatHit = nullptr;
ImGuiRenderFn g_originalImGuiRender = nullptr;
GetFighterFn g_getFighter = nullptr;
GetRealDamageDealerFn g_getRealDamageDealer = nullptr;
IsDescendantOfFn g_isDescendantOf = nullptr;
GetForegroundDrawListFn g_getForegroundDrawList = nullptr;
GetMainViewportFn g_getMainViewport = nullptr;
AddRectFilledFn g_addRectFilled = nullptr;
AddTextFn g_addText = nullptr;
AddTextWithFontFn g_addTextWithFont = nullptr;
ImFontAtlasBuildFn g_originalImFontAtlasBuild = nullptr;
AddFontFromFileTtfFn g_addFontFromFileTtf = nullptr;
GetChineseGlyphRangesFn g_getChineseGlyphRanges = nullptr;
GetImGuiIoFn g_getImGuiIo = nullptr;
FindGlyphNoFallbackFn g_findGlyphNoFallback = nullptr;
ImFont* g_chineseFont = nullptr;
ImFontAtlasPrefix* g_chineseFontAtlas = nullptr;
bool g_chineseFontInjectionAttempted = false;
bool g_chineseFontMissingLogged = false;

std::uintptr_t g_jumpRemainingOffset = 0;
std::uintptr_t g_fallingValueOffset = 0;
std::uintptr_t g_chargeValueOffset = 0;
std::uintptr_t g_chargeWasStolenOffset = 0;
std::uintptr_t g_chargeStealThisFrameOffset = 0;
std::uintptr_t g_groundFlagsOffset = 0;
std::uintptr_t g_iceStateOffset = 0;
std::uintptr_t g_fanStateOffset = 0;
std::uint8_t* g_windForceSkipImmediate = nullptr;
std::array<std::uint8_t*, 2> g_iceSurfaceMaskImmediates{};
bool g_windForcePatchApplied = false;
std::array<bool, 2> g_iceSurfacePatchesApplied{};
std::uint8_t* g_mio = nullptr;
void* g_combatSystem = nullptr;
void* g_game = nullptr;
RevealExploredFogFn g_revealExploredFog = nullptr;
std::size_t g_shieldPointsOffset = 0;
OpenMenuFn g_originalOpenMenu = nullptr;
GetFontSizeFn g_getFontSize = nullptr;
EquipTrinketFn g_equipTrinket = nullptr;
UnequipTrinketFn g_unequipTrinket = nullptr;
MioHasTrinketSlowFn g_originalMioHasTrinketSlow = nullptr;
bool g_loadoutEditorOpen = false;
std::uint8_t* g_trinketEditGate = nullptr;
bool g_trinketEditGatePatched = false;
int g_loadoutIndex = 0;
std::size_t g_additionalShieldsOffset = 0;
MapUpdateGameplayFn g_originalMapUpdateGameplay = nullptr;
CombatHitArray* g_combatHits = nullptr;
std::uintptr_t g_mioNodeOffset = 0;

constexpr std::uint32_t kDamageFlagHarmless = 0x02;
constexpr std::uint32_t kDamageFlagFinisher = 0x10;
constexpr std::array<float, 6> kOutgoingDamageMultipliers{
    0.5F, 1.0F, 1.5F, 2.0F, 3.0F, 5.0F};
constexpr std::array<const char*, 6> kOutgoingDamageMultiplierLabels{
    "0.5x", "1x", "1.5x", "2x", "3x", "5x"};
constexpr std::array<std::uint32_t, 7> kMoneyMultipliers{
    1, 2, 3, 5, 10, 20, 50};
constexpr std::array<const char*, 7> kMoneyMultiplierLabels{
    "1x", "2x", "3x", "5x", "10x", "20x", "50x"};
constexpr ULONGLONG kStablePointHoldMilliseconds = 1500;
constexpr std::uintptr_t kWindForceSkipImmediateRva = 0x9EC164;
constexpr std::array<std::uintptr_t, 2> kIceSurfaceMaskImmediateRvas{
    0x9ECE70, 0x9ECE8B};
// The engine keeps two separate trinket queries:
//   Mio::has_trinket        -> Mio::Trinket::active_trinket_set (bare id, e.g. "HUD")
//   Mio::has_trinket_equiped-> equipped list (ids are prefixed, "TRINKET:HUD")
// Game::update_camera drives Hud::opacity from has_trinket_equiped("TRINKET:HUD"),
// so that is the entry that actually decides whether the status HUD is drawn.
constexpr std::uintptr_t kMioHasTrinketRva = 0x9CFAF0;
constexpr std::uintptr_t kMioHasTrinketEquipedRva = 0x9E1130;
constexpr char kSelfAwarenessTrinketId[] = "HUD";
constexpr char kSelfAwarenessEquippedTrinketId[] = "TRINKET:HUD";
constexpr char kAnalyzerTrinketId[] = "ANALYZER";
constexpr char kAnalyzerEquippedTrinketId[] = "TRINKET:ANALYZER";
constexpr std::uintptr_t kGameRva = 0x10EFBF0;
constexpr std::size_t kGameHudOffset = 0x25118;
// Fast travel (probe, v1.3.20). Layouts verified against structs.json and the
// disassembly of Game::fast_travel_to(Vec<float,3>).
constexpr std::size_t kGameTravelMapOffset = 0x26EE8;
constexpr std::size_t kTravelNodePayloadOffset = 0x78;
constexpr std::size_t kTravelMapInitializedOffset = 0x00;
constexpr std::size_t kTravelMapCheckpointsOffset = 0x08;
constexpr std::size_t kTravelCheckpointStride = 0x50;
constexpr std::size_t kTravelCheckpointIdOffset = 0x00;
constexpr std::size_t kTravelCheckpointWorldPosOffset = 0x18;
constexpr std::size_t kTravelCheckpointInGameObjectOffset = 0x28;
constexpr std::size_t kTravelCheckpointDiscoveredOffset = 0x38;
constexpr std::size_t kTravelCheckpointCanTravelOffset = 0x39;
constexpr std::size_t kGameFastTravelOffset = 0x24BA0;
constexpr std::size_t kFastTravelStateOffset = 0x08;
// Game.open_travel_now: the request byte Travel_map::pre_sim_update consumes
// before calling Game::open_menu(4) itself (disassembly 0x17FB9B..0x17FBCD).
constexpr std::size_t kGameOpenTravelNowOffset = 0x2723B;
constexpr std::uintptr_t kTravelPreSimUpdateRva = 0x17FAD0;
constexpr std::uintptr_t kUpdateFastTravelsRva = 0x5F7900;
constexpr char kUpdateFastTravelsMethod[] =
    "public: void __cdecl Game::update_fast_travels(void)";
constexpr std::size_t kFastTravelDestCheckpointOffset = 0x20;
constexpr std::size_t kFastTravelIdSizeOffset = 0x30;
// Fast-travel arrival null-node guard. The arrival step in
// Game::update_fast_travels assumes the travel started at a checkpoint:
//     0x5F79BA  mov rax, qword ptr [rip+0xaf975f]  ; Mio::Checkpoint::node
//     0x5F79C1  mov rax, qword ptr [rax+0x78]      ; crashes when node is null
//     0x5F79C5  mov dword ptr [rax+0x48], 0        ; Checkpoint_node::state = 0
// The 7-byte load is redirected into a code cave that tests for null and skips
// the reset, leaving every non-null path byte-identical to vanilla.
constexpr std::uintptr_t kTravelArrivalLoadRva = 0x5F79BA;
constexpr std::uintptr_t kTravelArrivalSkipRva = 0x5F79CC;
constexpr std::array<std::uint8_t, 7> kTravelArrivalLoadOriginal{
    0x48, 0x8B, 0x05, 0x5F, 0x97, 0xAF, 0x00};
// The two instructions after the load that the cave re-emits:
//   0x5F79C1  48 8B 40 78             mov rax,[rax+0x78]
//   0x5F79C5  C7 40 48 00 00 00 00    mov dword [rax+0x48],0
constexpr std::array<std::uint8_t, 11> kTravelArrivalTailOriginal{
    0x48, 0x8B, 0x40, 0x78, 0xC7, 0x40, 0x48, 0x00, 0x00, 0x00, 0x00};
constexpr std::size_t kCheckpointNodeOffset = 0x1530;
constexpr char kTravelPreSimUpdateMethod[] =
    "public: void __cdecl Travel_map::pre_sim_update(struct Node2 *)";
constexpr std::size_t kHudNodePayloadOffset = 0x78;
constexpr std::size_t kHudOpacityOffset = 0x10;

// The game merges "explored but not committed" fog into the map only from a few
// call sites (checkpoints / tuners). map_update_gameplay is the per-frame entry
// of the map screen, so committing there refreshes the map whenever it is open
// without touching normal gameplay frames at all.
constexpr std::uintptr_t kRevealExploredFogRva = 0x5E3380;
constexpr std::uintptr_t kMapUpdateGameplayRva = 0xA2C1A0;

// Passive probe: the only safe way to learn how the tuner opens its menus is
// to watch Game::open_menu while the player uses one.
constexpr std::uintptr_t kOpenMenuRva = 0x5F0EF0;
constexpr std::uintptr_t kGetFontSizeRva = 0x4499B0;
constexpr float kPanelGlyphFallback = 17.0F;
constexpr std::uintptr_t kEquipTrinketRva = 0x9E1560;
constexpr std::uintptr_t kUnequipTrinketRva = 0x9E1A10;
constexpr std::uintptr_t kMioHasTrinketSlowRva = 0x9E13F0;
constexpr std::uintptr_t kMioMovementRvaUnused = 0;  // placeholder
constexpr std::size_t kGameCurrentMenuOffset = 0x24E40;
constexpr std::size_t kGameNextMenuOffset = 0x24E44;

// Tab_trinkets::ui_update decides whether the matrix is editable with three
// conditions, all inside 0x17ABE2..0x17AC06:
//     checkpoint.state == 2  &&  checkpoint.node != 0  &&
//     !checkpoint.node->disable_trinket_swap
// i.e. only while standing at a Network Gate that allows swapping. The whole
// block is replaced by "editable = true", so the three conditions - including
// the null-node test, which is what made the feature require a gate visit -
// disappear together and nothing is dereferenced:
//     mov ebx,1 ; jmp 0x17AC06 ; nop * 26
// Only the UI's own decision changes: every other reader of the checkpoint state
// (mio_body_anim, mio_movement, Game::update_checkpoints, ...) is untouched.
constexpr std::uintptr_t kTrinketEditGateRva = 0x17ABE2;
constexpr std::array<std::uint8_t, 36> kTrinketEditGateOriginal{
    0x83, 0x3D, 0x2F, 0x65, 0xF7, 0x00, 0x02, 0x75, 0x19, 0x48, 0x8B, 0x05,
    0x2E, 0x65, 0xF7, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x0D, 0x48, 0x8B, 0x40,
    0x78, 0x80, 0x78, 0x01, 0x00, 0x0F, 0x94, 0xC3, 0xEB, 0x02, 0x31, 0xDB};
constexpr std::array<std::uint8_t, 36> kTrinketEditGatePatched{
    0xBB, 0x01, 0x00, 0x00, 0x00,                            // mov ebx, 1
    0xE9, 0x1A, 0x00, 0x00, 0x00,                            // jmp 0x17AC06
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

// Mio::Life::shield_points / additional_shields are plain signed chars.
constexpr std::uintptr_t kMioLifeRva = 0x520;
constexpr std::uintptr_t kLifeShieldPointsRva = 0x264;
constexpr std::uintptr_t kLifeAdditionalShieldsRva = 0x270;

constexpr char kTrinketCostMethod[] =
    "int __cdecl trinket_slot_cost(struct String const &)";
constexpr char kMioHasTrinketMethod[] =
    "public: bool __cdecl Mio::has_trinket(struct String const &)";
constexpr char kMioHasTrinketEquipedMethod[] =
    "public: bool __cdecl Mio::has_trinket_equiped(struct String const &)";
constexpr char kRevealExploredFogMethod[] =
    "public: bool __cdecl Game::reveal_explored_fog_of_war(void)";
constexpr char kMapUpdateGameplayMethod[] =
    "void __cdecl map_update_gameplay(void)";
constexpr char kOpenMenuMethod[] =
    "public: void __cdecl Game::open_menu(enum Game::Kind_menu)";
constexpr char kGetFontSizeMethod[] =
    "float __cdecl ImGui::GetFontSize(void)";
constexpr char kEquipTrinketMethod[] =
    "public: void __cdecl Mio::equip_trinket(struct String const &)";
constexpr char kUnequipTrinketMethod[] =
    "public: void __cdecl Mio::unequip_trinket(struct String const &)";
constexpr char kMioHasTrinketSlowMethod[] =
    "public: bool __cdecl Mio::has_trinket_slow(struct String const &)";
constexpr char kLocaTryTranslateMethod[] =
    "public: struct String * __cdecl Loca::try_translate(struct String const "
    "&)";
constexpr char kLocaTranslateMethod[] =
    "public: struct String __cdecl Loca::translate(struct String const &,enum "
    "Language,struct String const &)";
constexpr char kMioTakeDamageMethod[] =
    "void __cdecl mio_take_damage(struct Mio *,struct Vec<float,3>,struct "
    "Damage_info const &)";
constexpr char kMioTakePlatformDamageMethod[] =
    "void __cdecl mio_take_platform_damage(struct Mio *,struct Node2 *,enum "
    "Mio::Platforming_death_type,struct Vec<float,3>,struct Vec<float,3>)";
constexpr char kUpdateJumpMethod[] =
    "void __cdecl update_jump(struct Mio *)";
constexpr char kUpdateChargeMethod[] =
    "void __cdecl update_charge(struct Mio *)";
constexpr char kUpdateHookMethod[] =
    "void __cdecl update_hook(struct Mio *)";
constexpr char kUpdateSpiderMethod[] =
    "void __cdecl update_spider(struct Mio *)";
constexpr char kMioMovementMethod[] =
    "void __cdecl mio_movement(struct Mio *)";
constexpr char kMioTakePlatformDamageSimpleMethod[] =
    "void __cdecl mio_take_platform_damage(struct Mio *,struct Node2 *)";
constexpr char kLootSpawnMethod[] =
    "public: void __cdecl Loot::spawn(struct Vec<float,3>,enum "
    "Fx_system::Droplet_cloud_size,struct Vec<float,3>,enum "
    "Loot::Spawn_flags,struct String const &)const ";
constexpr char kSpawnDeathCoinsFxMethod[] =
    "public: struct Node2 * __cdecl Fx_system::spawn_death_coins_fx(struct "
    "Vec<float,3>,unsigned int,enum Fx_system::Droplet_cloud_size)";
constexpr char kPushCombatHitMethod[] =
    "public: struct Combat_hit * __cdecl Array<struct Combat_hit>::push(struct "
    "Combat_hit)";
constexpr char kGetFighterMethod[] =
    "public: struct Fighter * __cdecl Combat_system::get_fighter(struct Node2 "
    "*)";
constexpr char kGetRealDamageDealerMethod[] =
    "struct Fighter * __cdecl get_real_damage_dealer(struct Fighter *)";
constexpr char kIsDescendantOfMethod[] =
    "public: bool __cdecl Node2::is_descendant_of(struct Node2 *)";
constexpr char kImGuiRenderMethod[] =
    "void __cdecl ImGui::Render(void)";
constexpr char kGetForegroundDrawListMethod[] =
    "struct ImDrawList * __cdecl ImGui::GetForegroundDrawList(void)";
constexpr char kGetMainViewportMethod[] =
    "struct ImGuiViewport * __cdecl ImGui::GetMainViewport(void)";
constexpr char kAddRectFilledMethod[] =
    "public: void __cdecl ImDrawList::AddRectFilled(struct ImVec2 const "
    "&,struct ImVec2 const &,unsigned int,float,int)";
constexpr char kAddTextMethod[] =
    "public: void __cdecl ImDrawList::AddText(struct ImVec2 const &,unsigned "
    "int,char const *,char const *)";
constexpr char kAddTextWithFontMethod[] =
    "public: void __cdecl ImDrawList::AddText(struct ImFont const *,float,"
    "struct ImVec2 const &,unsigned int,char const *,char const *,float,"
    "struct ImVec4 const *)";
constexpr char kImFontAtlasBuildMethod[] =
    "public: bool __cdecl ImFontAtlas::Build(void)";
constexpr char kAddFontFromFileTtfMethod[] =
    "public: struct ImFont * __cdecl ImFontAtlas::AddFontFromFileTTF(char "
    "const *,float,struct ImFontConfig const *,unsigned short const *)";
constexpr char kGetChineseGlyphRangesMethod[] =
    "public: unsigned short const * __cdecl "
    "ImFontAtlas::GetGlyphRangesChineseSimplifiedCommon(void)";
constexpr char kGetImGuiIoMethod[] =
    "struct ImGuiIO & __cdecl ImGui::GetIO(void)";
constexpr char kFindGlyphNoFallbackMethod[] =
    "public: struct ImFontGlyph const * __cdecl "
    "ImFont::FindGlyphNoFallback(unsigned short)const ";

struct KeyLatch {
    int primary;
    int secondary;
    bool wasDown = false;

    bool Down() const {
        return (GetAsyncKeyState(primary) & 0x8000) != 0 ||
               (secondary != 0 &&
                (GetAsyncKeyState(secondary) & 0x8000) != 0);
    }

    void Synchronize() {
        wasDown = Down();
    }

    bool Pressed() {
        const bool down = Down();
        const bool pressed = down && !wasDown;
        wasDown = down;
        return pressed;
    }
};

KeyLatch g_panelKey{'0', VK_NUMPAD0};
KeyLatch g_noHitKey{'1', VK_NUMPAD1};
KeyLatch g_zeroDamageKey{'2', VK_NUMPAD2};
KeyLatch g_infiniteJumpKey{'3', VK_NUMPAD3};
KeyLatch g_zeroEnergyKey{'4', VK_NUMPAD4};
KeyLatch g_damageMultiplierKey{'5', VK_NUMPAD5};
KeyLatch g_ignoreWindKey{'6', VK_NUMPAD6};
KeyLatch g_ignoreIceKey{'7', VK_NUMPAD7};
KeyLatch g_moneyMultiplierKey{'8', VK_NUMPAD8};
KeyLatch g_stablePointKey{'9', VK_NUMPAD9};
KeyLatch g_editorUpKey{VK_UP};
KeyLatch g_editorDownKey{VK_DOWN};
KeyLatch g_editorLeftKey{VK_LEFT};
KeyLatch g_editorRightKey{VK_RIGHT};
KeyLatch g_editorToggleKey{VK_RETURN, VK_SPACE};
bool g_keysInitialized = false;
ULONGLONG g_stablePointHoldStarted = 0;
bool g_stablePointHoldTriggered = false;
float g_stablePointHoldProgress = 0.0F;

thread_local bool g_allowForcedPlatformDamage = false;
thread_local std::uint32_t g_lootSpawnDepth = 0;

void TriggerStablePointReturn();
void ClearIgnoredEnvironmentState(void* mio);
bool UpdateEnvironmentCodePatches();
void LogDiagnostics();
void ProbeTravelMap();
void RequestTravelMenu();
void ServicePendingTravelMenu();
void WriteCrashState(MioQol::Runtime::CrashEmitFn emit);
void ToggleTrinket(std::size_t index);
void DrawLoadoutOverlay();
bool UpdateTrinketEditPatches();
bool UpdateTravelArrivalPatch();

constexpr float kChinesePanelFontSize = 24.0F;

// The self-drawn loadout editor (former Ctrl+4) is retired: Ctrl+6 makes the
// game's own matrix editable anywhere, which is strictly better. The
// implementation below is kept because it is the only code path that calls
// Mio::equip_trinket / Mio::unequip_trinket directly, and it is useful for
// experiments. Flip this to true and add a key binding to bring it back.
constexpr bool kEnableLoadoutEditor = false;

constexpr std::uint32_t ImColor(std::uint8_t red, std::uint8_t green,
                                std::uint8_t blue, std::uint8_t alpha = 255) {
    return static_cast<std::uint32_t>(red) |
           (static_cast<std::uint32_t>(green) << 8) |
           (static_cast<std::uint32_t>(blue) << 16) |
           (static_cast<std::uint32_t>(alpha) << 24);
}

bool GameHasFocus() {
    const HWND foreground = GetForegroundWindow();
    if (foreground == nullptr || foreground == GetConsoleWindow()) {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(foreground, &processId);
    return processId == GetCurrentProcessId();
}

bool SetExecutableByte(std::uint8_t* address, std::uint8_t original,
                       std::uint8_t replacement, bool enabled,
                       bool& applied, const char* label) {
    if (address == nullptr) {
        Runtime::Log(std::string(label) + " patch address is unavailable.");
        return false;
    }

    const std::uint8_t expected = applied ? replacement : original;
    const std::uint8_t desired = enabled ? replacement : original;
    if (*address != expected && *address != desired) {
        Runtime::Log(std::string(label) +
                     " patch byte was changed by another component.");
        return false;
    }
    if (*address == desired) {
        applied = enabled;
        return true;
    }

    DWORD oldProtection = 0;
    if (!VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE,
                        &oldProtection)) {
        Runtime::Log(std::string("VirtualProtect failed for ") + label +
                     ".");
        return false;
    }
    *address = desired;
    FlushInstructionCache(GetCurrentProcess(), address, 1);
    DWORD ignoredProtection = 0;
    const bool restored =
        VirtualProtect(address, 1, oldProtection, &ignoredProtection) != 0;
    applied = enabled;
    if (!restored) {
        Runtime::Log(std::string("Protection restore failed for ") + label +
                     ".");
    }
    return restored;
}

// Same contract as SetExecutableByte, for a short instruction sequence.
bool SetExecutableBytes(std::uint8_t* address,
                        const std::uint8_t* original,
                        const std::uint8_t* replacement, std::size_t length,
                        bool enabled, bool& applied, const char* label) {
    if (address == nullptr) {
        Runtime::Log(std::string(label) + " patch address is unavailable.");
        return false;
    }
    const std::uint8_t* expected = applied ? replacement : original;
    const std::uint8_t* desired = enabled ? replacement : original;
    if (std::memcmp(address, expected, length) != 0 &&
        std::memcmp(address, desired, length) != 0) {
        Runtime::Log(std::string(label) +
                     " patch bytes were changed by another component.");
        return false;
    }
    if (std::memcmp(address, desired, length) == 0) {
        applied = enabled;
        return true;
    }

    DWORD oldProtection = 0;
    if (!VirtualProtect(address, length, PAGE_EXECUTE_READWRITE,
                        &oldProtection)) {
        Runtime::Log(std::string("VirtualProtect failed for ") + label + ".");
        return false;
    }
    std::memcpy(address, desired, length);
    FlushInstructionCache(GetCurrentProcess(), address, length);
    DWORD ignoredProtection = 0;
    const bool restored =
        VirtualProtect(address, length, oldProtection, &ignoredProtection) != 0;
    applied = enabled;
    if (!restored) {
        Runtime::Log(std::string("Protection restore failed for ") + label +
                     ".");
    }
    return restored;
}

bool UpdateTrinketEditPatches() {
    const bool enabled =
        Runtime::forceTrinketEdit.load(std::memory_order_relaxed);
    return SetExecutableBytes(
        g_trinketEditGate, kTrinketEditGateOriginal.data(),
        kTrinketEditGatePatched.data(), kTrinketEditGateOriginal.size(),
        enabled, g_trinketEditGatePatched, "trinket edit gate");
}

// Allocates executable memory within +-2 GB of the anchor, which is required
// for the 5-byte E9 jump that redirects the original instruction.
std::uint8_t* AllocateNear(std::uint8_t* anchor) {
    const auto base = reinterpret_cast<std::uintptr_t>(anchor);
    for (std::uintptr_t delta = 0x10000; delta < 0x40000000;
         delta += 0x10000) {
        for (const int direction : {1, -1}) {
            const auto hint = static_cast<std::uintptr_t>(
                static_cast<std::intptr_t>(base) +
                static_cast<std::intptr_t>(delta) * direction);
            if (auto* const memory = static_cast<std::uint8_t*>(VirtualAlloc(
                    reinterpret_cast<void*>(hint), 0x1000,
                    MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
                memory != nullptr) {
                return memory;
            }
        }
    }
    return nullptr;
}

// Emits the guard code and returns the cave address (nullptr on failure).
std::uint8_t* BuildTravelArrivalCave(void* checkpointNodeAddress,
                                    std::uint8_t* returnAddress) {
    auto* const cave = AllocateNear(returnAddress);
    if (cave == nullptr) {
        return nullptr;
    }
    const auto distance = static_cast<std::intptr_t>(
        reinterpret_cast<std::uintptr_t>(cave) -
        reinterpret_cast<std::uintptr_t>(returnAddress));
    if (distance > 0x7FFF0000 || distance < -0x7FFF0000) {
        VirtualFree(cave, 0, MEM_RELEASE);
        Runtime::Log("Fast-travel arrival guard cave is out of jump range.");
        return nullptr;
    }
    std::size_t offset = 0;
    // mov rax, <address of Mio::Checkpoint::node>
    cave[offset++] = 0x48;
    cave[offset++] = 0xB8;
    const auto address = reinterpret_cast<std::uint64_t>(checkpointNodeAddress);
    std::memcpy(cave + offset, &address, sizeof(address));
    offset += sizeof(address);
    // mov rax, [rax]
    cave[offset++] = 0x48;
    cave[offset++] = 0x8B;
    cave[offset++] = 0x00;
    // test rax, rax
    cave[offset++] = 0x48;
    cave[offset++] = 0x85;
    cave[offset++] = 0xC0;
    // je skip
    const std::size_t jumpToSkip = offset;
    cave[offset++] = 0x74;
    cave[offset++] = 0x00;
    // mov rax, [rax+0x78]
    cave[offset++] = 0x48;
    cave[offset++] = 0x8B;
    cave[offset++] = 0x40;
    cave[offset++] = 0x78;
    // mov dword [rax+0x48], 0
    cave[offset++] = 0xC7;
    cave[offset++] = 0x40;
    cave[offset++] = 0x48;
    cave[offset++] = 0x00;
    cave[offset++] = 0x00;
    cave[offset++] = 0x00;
    cave[offset++] = 0x00;
    // jmp returnAddress (skip path end)
    const std::size_t jumpBackAfterWork = offset;
    cave[offset++] = 0xE9;
    offset += 4;
    // skip:
    const std::size_t skipOffset = offset;
    const std::size_t jumpBackOnSkip = offset;
    cave[offset++] = 0xE9;
    offset += 4;

    cave[jumpToSkip + 1] =
        static_cast<std::uint8_t>(skipOffset - (jumpToSkip + 2));
    const auto target = reinterpret_cast<std::uintptr_t>(returnAddress);
    for (const std::size_t site : {jumpBackAfterWork, jumpBackOnSkip}) {
        const auto from = reinterpret_cast<std::uintptr_t>(cave + site + 5);
        const auto relative = static_cast<std::int32_t>(target - from);
        std::memcpy(cave + site + 1, &relative, sizeof(relative));
    }
    FlushInstructionCache(GetCurrentProcess(), cave, offset);
    return cave;
}

bool UpdateTravelArrivalPatch() {
    const bool enabled =
        Runtime::travelArrivalFix.load(std::memory_order_relaxed);
    if (!enabled) {
        return SetExecutableBytes(g_travelArrivalLoad,
                                  kTravelArrivalLoadOriginal.data(),
                                  kTravelArrivalLoadOriginal.data(),
                                  kTravelArrivalLoadOriginal.size(), false,
                                  g_travelArrivalPatched,
                                  "fast-travel arrival guard");
    }
    if (g_travelArrivalLoad == nullptr) {
        return false;
    }
    // The cave re-emits the two instructions after the load, so they must be
    // exactly what we expect. A future game build could keep the 7-byte load
    // signature but change what follows; refuse to patch in that case.
    const auto* const tail =
        g_travelArrivalLoad + kTravelArrivalLoadOriginal.size();
    if (std::memcmp(tail, kTravelArrivalTailOriginal.data(),
                    kTravelArrivalTailOriginal.size()) != 0) {
        Runtime::Log("Fast-travel arrival guard: instructions after the load "
                     "changed; fix disabled.");
        Runtime::AppendDiagnostic(
            "travel: arrival guard disabled (tail signature mismatch)");
        return false;
    }
    // Build the jump-back target from the validated load address. Never derive
    // it from g_game: that is the game object (module base + 0x10EFBF0), not
    // the module base - the v1.3.24-v1.3.30 bug that crashed normal travel.
    const auto* const arrivalReturn =
        g_travelArrivalLoad + (kTravelArrivalSkipRva - kTravelArrivalLoadRva);
    MEMORY_BASIC_INFORMATION returnInfo{};
    const DWORD returnProtection =
        VirtualQuery(arrivalReturn, &returnInfo, sizeof(returnInfo)) ==
                sizeof(returnInfo)
            ? (returnInfo.Protect & 0xFF)
            : 0;
    const bool returnExecutable =
        returnProtection == PAGE_EXECUTE ||
        returnProtection == PAGE_EXECUTE_READ ||
        returnProtection == PAGE_EXECUTE_READWRITE ||
        returnProtection == PAGE_EXECUTE_WRITECOPY;
    if (returnInfo.State != MEM_COMMIT || !returnExecutable) {
        Runtime::Log("Fast-travel arrival guard: jump-back target is not "
                     "executable; fix disabled.");
        Runtime::AppendDiagnostic(
            "travel: arrival guard disabled (return target not executable)");
        return false;
    }
    if (g_travelArrivalCave == nullptr) {
        g_travelArrivalCave = BuildTravelArrivalCave(
            static_cast<std::uint8_t*>(g_game) + kCheckpointNodeOffset,
            const_cast<std::uint8_t*>(arrivalReturn));
        if (g_travelArrivalCave == nullptr) {
            Runtime::Log("Fast-travel arrival guard cave allocation failed.");
            return false;
        }
        g_travelArrivalReplacement = kTravelArrivalLoadOriginal;
        g_travelArrivalReplacement[0] = 0xE9;
        const auto from = reinterpret_cast<std::uintptr_t>(g_travelArrivalLoad) +
                          5;
        const auto relative = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(g_travelArrivalCave) - from);
        std::memcpy(&g_travelArrivalReplacement[1], &relative,
                    sizeof(relative));
        g_travelArrivalReplacement[5] = 0x90;
        g_travelArrivalReplacement[6] = 0x90;
    }
    const bool ok = SetExecutableBytes(
        g_travelArrivalLoad, kTravelArrivalLoadOriginal.data(),
        g_travelArrivalReplacement.data(), kTravelArrivalLoadOriginal.size(),
        true, g_travelArrivalPatched, "fast-travel arrival guard");
    char line[128]{};
    std::snprintf(line, sizeof(line),
                  "travel: arrival guard patched=%d cave=%p load=%p", ok ? 1 : 0,
                  static_cast<void*>(g_travelArrivalCave),
                  static_cast<void*>(g_travelArrivalLoad));
    Runtime::AppendDiagnostic(line);
    return ok;
}

bool UpdateEnvironmentCodePatches() {
    const bool ignoreWind =
        Runtime::ignoreWind.load(std::memory_order_relaxed);
    const bool ignoreIce =
        Runtime::ignoreIce.load(std::memory_order_relaxed);

    bool success = SetExecutableByte(
        g_windForceSkipImmediate, 0x00, 0x01, ignoreWind,
        g_windForcePatchApplied, "wind-force gate");
    for (std::size_t index = 0;
         index < g_iceSurfaceMaskImmediates.size(); ++index) {
        success = SetExecutableByte(
                      g_iceSurfaceMaskImmediates[index], 0x04, 0x00,
                      ignoreIce, g_iceSurfacePatchesApplied[index],
                      "ice-surface mask") &&
                  success;
    }
    return success;
}

void ToggleSetting(std::atomic_bool& setting, const char* label) {
    const bool next = !setting.load(std::memory_order_relaxed);
    setting.store(next, std::memory_order_relaxed);
    Runtime::SaveSettings();
    Runtime::Log(std::string(label) + (next ? " enabled." : " disabled."));
}

std::uint32_t CurrentDamageMultiplierIndex() {
    const std::uint32_t index =
        Runtime::outgoingDamageMultiplierIndex.load(std::memory_order_relaxed);
    return index < kOutgoingDamageMultipliers.size() ? index : 1;
}

void CycleDamageMultiplierSetting() {
    const std::uint32_t next =
        (CurrentDamageMultiplierIndex() + 1) %
        static_cast<std::uint32_t>(kOutgoingDamageMultipliers.size());
    Runtime::outgoingDamageMultiplierIndex.store(next,
                                                 std::memory_order_relaxed);
    Runtime::SaveSettings();
    Runtime::Log(std::string("Outgoing damage multiplier: ") +
                 kOutgoingDamageMultiplierLabels[next] + ".");
}

std::uint32_t CurrentMoneyMultiplierIndex() {
    const std::uint32_t index =
        Runtime::moneyMultiplierIndex.load(std::memory_order_relaxed);
    return index < kMoneyMultipliers.size() ? index : 0;
}

void CycleMoneyMultiplierSetting() {
    const std::uint32_t next =
        (CurrentMoneyMultiplierIndex() + 1) %
        static_cast<std::uint32_t>(kMoneyMultipliers.size());
    Runtime::moneyMultiplierIndex.store(next, std::memory_order_relaxed);
    Runtime::SaveSettings();
    Runtime::Log(std::string("Money multiplier: ") +
                 kMoneyMultiplierLabels[next] + ".");
}

void ResetStablePointHold() {
    g_stablePointHoldStarted = 0;
    g_stablePointHoldTriggered = false;
    g_stablePointHoldProgress = 0.0F;
}

void SynchronizeHotkeys() {
    g_panelKey.Synchronize();
    g_noHitKey.Synchronize();
    g_zeroDamageKey.Synchronize();
    g_infiniteJumpKey.Synchronize();
    g_zeroEnergyKey.Synchronize();
    g_damageMultiplierKey.Synchronize();
    g_ignoreWindKey.Synchronize();
    g_ignoreIceKey.Synchronize();
    g_moneyMultiplierKey.Synchronize();
    g_stablePointKey.Synchronize();
}

// Logs every menu transition with its kind so a recorded tuner interaction can be
// replayed exactly. Never changes behaviour.
void __fastcall HookOpenMenu(void* game, std::uint32_t kind) {
    if (g_originalOpenMenu == nullptr) {
        return;
    }
    char line[96]{};
    std::snprintf(line, sizeof(line), "open_menu kind=%u", kind);
    Runtime::AppendDiagnostic(line);
    g_originalOpenMenu(game, kind);
}

// Raises Game.open_travel_now, the same request byte the tuner uses. The
// travel-map node consumes it and calls Game::open_menu(4) itself, in its own
// context. The mod must NOT call open_menu directly: that sets current_menu
// without building the menu UI and then blocks every later menu request.
void RequestTravelMenu() {
    if (g_game == nullptr) {
        Runtime::AppendDiagnostic("travel: game pointer is null");
        return;
    }
    std::uint32_t current = 0;
    std::uint8_t request = 0;
    __try {
        const auto* const game = static_cast<const std::uint8_t*>(g_game);
        current = *reinterpret_cast<const std::uint32_t*>(
            game + kGameCurrentMenuOffset);
        request = *reinterpret_cast<const std::uint8_t*>(
            game + kGameOpenTravelNowOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Runtime::AppendDiagnostic("travel: request read failed");
        return;
    }
    if (current != 0) {
        char line[96]{};
        std::snprintf(line, sizeof(line),
                      "travel: ignored, a menu is already open (%u)",
                      current);
        Runtime::AppendDiagnostic(line);
        return;
    }
    if (request != 0) {
        Runtime::AppendDiagnostic("travel: request already pending");
        return;
    }
    __try {
        *reinterpret_cast<std::uint8_t*>(
            static_cast<std::uint8_t*>(g_game) + kGameOpenTravelNowOffset) = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Runtime::AppendDiagnostic("travel: request write failed");
        return;
    }
    g_travelRequestFrames = 0;
    g_travelRequestPending.store(true, std::memory_order_relaxed);
    Runtime::Breadcrumb("ctrl3: open_travel_now raised");
    Runtime::AppendDiagnostic("travel: open_travel_now raised");
}

// Reports whether the travel-map node consumed the request; if nothing consumed
// it, clears the byte again so it cannot fire unexpectedly later.
void ServicePendingTravelMenu() {
    if (!g_travelRequestPending.load(std::memory_order_relaxed)) {
        return;
    }
    if (g_game == nullptr) {
        g_travelRequestPending.store(false, std::memory_order_relaxed);
        return;
    }
    std::uint8_t request = 1;
    std::uint32_t current = 0;
    __try {
        const auto* const game = static_cast<const std::uint8_t*>(g_game);
        request = *reinterpret_cast<const std::uint8_t*>(
            game + kGameOpenTravelNowOffset);
        current = *reinterpret_cast<const std::uint32_t*>(
            game + kGameCurrentMenuOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_travelRequestPending.store(false, std::memory_order_relaxed);
        return;
    }
    if (request == 0) {
        char line[140]{};
        std::snprintf(line, sizeof(line),
                      "travel: request consumed after %u frames, menu=%u, "
                      "pre_sim_calls=%u",
                      g_travelRequestFrames, current, g_travelPreSimCalls);
        Runtime::Breadcrumb("travel: request consumed by the game");
        Runtime::AppendDiagnostic(line);
        g_travelRequestPending.store(false, std::memory_order_relaxed);
        g_travelRequestFrames = 0;
        return;
    }
    if (++g_travelRequestFrames > 180) {
        __try {
            *reinterpret_cast<std::uint8_t*>(
                static_cast<std::uint8_t*>(g_game) + kGameOpenTravelNowOffset) =
                0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        char line[140]{};
        std::snprintf(line, sizeof(line),
                      "travel: request NOT consumed (pre_sim_calls=%u) - the "
                      "travel-map node is not running here",
                      g_travelPreSimCalls);
        Runtime::Breadcrumb("travel: request timed out");
        Runtime::AppendDiagnostic(line);
        g_travelRequestPending.store(false, std::memory_order_relaxed);
        g_travelRequestFrames = 0;
    }
}

// Arrival fix: when the travel started outside a checkpoint, Mio::Checkpoint::node
// is null and the arrival step would dereference a stale destination pointer.
// Zeroing dest_checkpoint hands the decision back to the game, which re-resolves
// it from fast_travel_id through find_checkpoint() and validates the result.
void __fastcall HookUpdateFastTravels(void* game) {
    if (game != nullptr) {
        __try {
            auto* const bytes = static_cast<std::uint8_t*>(game);
            const int state = *reinterpret_cast<const int*>(
                bytes + kGameFastTravelOffset + kFastTravelStateOffset);
            const void* const node = *reinterpret_cast<void* const*>(
                bytes + kCheckpointNodeOffset);
            auto* const dest = reinterpret_cast<void**>(
                bytes + kGameFastTravelOffset + kFastTravelDestCheckpointOffset);
            const std::uint32_t idSize = *reinterpret_cast<const std::uint32_t*>(
                bytes + kGameFastTravelOffset + kFastTravelIdSizeOffset);
            if (state == 0) {
                g_arrivalDestDropped = false;
            }
            if (state == 2 && node == nullptr && *dest != nullptr &&
                !g_arrivalDestDropped) {
                g_arrivalDestDropped = true;
                char line[192]{};
                std::snprintf(line, sizeof(line),
                              "travel: arrival without checkpoint, dropping "
                              "dest=%p (id_size=%u)",
                              *dest, idSize);
                Runtime::Breadcrumb(line);
                Runtime::AppendDiagnostic(line);
                *dest = nullptr;
            } else if (state != 0 && g_fastTravelLogBudget > 0) {
                --g_fastTravelLogBudget;
                char line[192]{};
                std::snprintf(line, sizeof(line),
                              "travel: state=%d node=%p dest=%p id_size=%u",
                              state, node, *dest, idSize);
                Runtime::AppendDiagnostic(line);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    g_originalUpdateFastTravels(game);
}

// Read-only probe: counts Travel_map::pre_sim_update calls, so the log shows
// whether that node runs at the player's current location.
void __fastcall HookTravelPreSimUpdate(void* travelMap, void* node) {
    ++g_travelPreSimCalls;
    const std::uint32_t calls = g_travelPreSimCalls;
    if (calls == 1 || (calls % 600) == 0) {
        char line[96]{};
        std::snprintf(line, sizeof(line), "travel: pre_sim_update calls=%u",
                      calls);
        Runtime::AppendDiagnostic(line);
    }
    g_originalTravelPreSimUpdate(travelMap, node);
}

// Kind_menu values recorded from a real tuner interaction: 4 = travel map,
// 1 = trinket screen. Calling Game::open_menu() from the render hook only flips
// the state fields without building the UI (and leaves audio parameters reading
// a half-open menu), so instead the pending field Game::next_menu is set: the
// game's own fixed update applies it at the right moment.
void RequestNextMenu(std::uint32_t kind, const char* label) {
    if (g_game == nullptr) {
        Runtime::Log(std::string(label) + " is unavailable on this build.");
        return;
    }
    auto* const gameBytes = static_cast<std::uint8_t*>(g_game);
    auto* const currentMenu =
        reinterpret_cast<std::uint32_t*>(gameBytes + 0x24E40);
    auto* const nextMenu =
        reinterpret_cast<std::uint32_t*>(gameBytes + 0x24E44);
    char line[128]{};
    std::snprintf(line, sizeof(line), "next_menu request kind=%u current=%u",
                  kind, *currentMenu);
    Runtime::AppendDiagnostic(line);
    if (*currentMenu == kind) {
        return;
    }
    *nextMenu = kind;
    Runtime::Log(std::string(label) + " queued.");
}

void HandleHotkeys() {
    if (!g_keysInitialized) {
        SynchronizeHotkeys();
        g_keysInitialized = true;
        return;
    }

    if (!GameHasFocus()) {
        SynchronizeHotkeys();
        ResetStablePointHold();
        return;
    }

    const bool controlDown =
        (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;

    if (g_panelKey.Pressed()) {
        if (controlDown) {
            ToggleSetting(Runtime::reducedCharmCost,
                          "Reduced charm cost");
        } else {
            ToggleSetting(Runtime::overlayVisible, "Status panel");
        }
    }
    if (g_noHitKey.Pressed()) {
        if (controlDown) {
            ToggleSetting(Runtime::forceSelfAwarenessHud,
                          "Self-Awareness HUD");
        } else {
            ToggleSetting(Runtime::noHit, "No-hit");
        }
    }
    if (g_zeroDamageKey.Pressed()) {
        if (controlDown) {
            ToggleSetting(Runtime::liveMapReveal, "Live map reveal");
        } else {
            ToggleSetting(Runtime::zeroDamage, "Zero damage");
        }
    }
    if (g_infiniteJumpKey.Pressed()) {
        if (controlDown) {
            ProbeTravelMap();
            RequestTravelMenu();
        } else {
            ToggleSetting(Runtime::infiniteDoubleJump, "Infinite double jump");
        }
    }
    if (g_zeroEnergyKey.Pressed()) {
        if (controlDown && kEnableLoadoutEditor) {
            g_loadoutEditorOpen = !g_loadoutEditorOpen;
            Runtime::Log(g_loadoutEditorOpen ? "Loadout editor opened."
                                             : "Loadout editor closed.");
        } else if (!controlDown) {
            ToggleSetting(Runtime::zeroEnergyCost, "Zero energy cost");
        }
    }

    if (kEnableLoadoutEditor && g_loadoutEditorOpen) {
        if (g_editorUpKey.Pressed()) {
            g_loadoutIndex = (std::max)(0, g_loadoutIndex - 1);
        }
        if (g_editorDownKey.Pressed()) {
            g_loadoutIndex = (std::min)(41, g_loadoutIndex + 1);
        }
        if (g_editorLeftKey.Pressed()) {
            g_loadoutIndex = (std::max)(0, g_loadoutIndex - 21);
        }
        if (g_editorRightKey.Pressed()) {
            g_loadoutIndex = (std::min)(41, g_loadoutIndex + 21);
        }
        if (g_editorToggleKey.Pressed()) {
            ToggleTrinket(static_cast<std::size_t>(g_loadoutIndex));
        }
    }
    if (g_damageMultiplierKey.Pressed()) {
        if (controlDown) {
            ToggleSetting(Runtime::forceAnalyzerHud, "Enemy health bars");
        } else {
            CycleDamageMultiplierSetting();
        }
    }
    if (g_ignoreWindKey.Pressed()) {
        if (controlDown) {
            ToggleSetting(Runtime::forceTrinketEdit, "Trinket edit anywhere");
            UpdateTrinketEditPatches();
        } else {
            ToggleSetting(Runtime::ignoreWind, "Ignore wind");
            UpdateEnvironmentCodePatches();
        }
    }
    if (g_ignoreIceKey.Pressed()) {
        ToggleSetting(Runtime::ignoreIce, "Ignore ice");
        UpdateEnvironmentCodePatches();
    }
    if (g_moneyMultiplierKey.Pressed()) {
        CycleMoneyMultiplierSetting();
    }

    const bool stablePointPressed = g_stablePointKey.Pressed();
    const bool stablePointDown = g_stablePointKey.Down();
    if (!stablePointDown) {
        ResetStablePointHold();
    } else {
        const ULONGLONG now = GetTickCount64();
        if (stablePointPressed || g_stablePointHoldStarted == 0) {
            g_stablePointHoldStarted = now;
            g_stablePointHoldTriggered = false;
        }
        const ULONGLONG elapsed = now - g_stablePointHoldStarted;
        g_stablePointHoldProgress = (std::min)(
            1.0F, static_cast<float>(elapsed) /
                      static_cast<float>(kStablePointHoldMilliseconds));
        if (!g_stablePointHoldTriggered &&
            elapsed >= kStablePointHoldMilliseconds) {
            g_stablePointHoldTriggered = true;
            TriggerStablePointReturn();
        }
    }
}

ImFont* FindChineseFontInAtlas(ImFontAtlasPrefix* atlas) {
    if (atlas == nullptr || g_findGlyphNoFallback == nullptr ||
        atlas->fonts.size <= 0 || atlas->fonts.size > 128 ||
        atlas->fonts.data == nullptr) {
        return nullptr;
    }

    for (std::int32_t index = 0; index < atlas->fonts.size; ++index) {
        ImFont* const font = atlas->fonts.data[index];
        if (font != nullptr &&
            g_findGlyphNoFallback(font, static_cast<std::uint16_t>(u'中')) !=
                nullptr &&
            g_findGlyphNoFallback(font, static_cast<std::uint16_t>(u'开')) !=
                nullptr) {
            return font;
        }
    }
    return nullptr;
}

std::string FindSystemChineseFontPath() {
    char windowsDirectory[MAX_PATH]{};
    const UINT length =
        GetWindowsDirectoryA(windowsDirectory, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }

    const std::array<const char*, 5> candidates{
        "NotoSansSC-VF.ttf", "msyh.ttc", "Deng.ttf", "simhei.ttf",
        "simsun.ttc"};
    std::string fontsDirectory(windowsDirectory, length);
    fontsDirectory.push_back(static_cast<char>(0x5C));
    fontsDirectory += "Fonts";
    fontsDirectory.push_back(static_cast<char>(0x5C));
    for (const char* candidate : candidates) {
        const std::string path = fontsDirectory + candidate;
        const DWORD attributes = GetFileAttributesA(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            return path;
        }
    }
    return {};
}

bool __fastcall HookImFontAtlasBuild(ImFontAtlasPrefix* atlas) {
    if (atlas != g_chineseFontAtlas) {
        g_chineseFontAtlas = atlas;
        g_chineseFont = nullptr;
        g_chineseFontInjectionAttempted = false;
        g_chineseFontMissingLogged = false;
    }

    if (atlas != nullptr && Runtime::UseSimplifiedChinese()) {
        g_chineseFont = FindChineseFontInAtlas(atlas);
        if (g_chineseFont == nullptr && !g_chineseFontInjectionAttempted) {
            g_chineseFontInjectionAttempted = true;
            const std::string fontPath = FindSystemChineseFontPath();
            const std::uint16_t* const glyphRanges =
                g_getChineseGlyphRanges(atlas);
            if (!fontPath.empty() && glyphRanges != nullptr) {
                g_chineseFont = g_addFontFromFileTtf(
                    atlas, fontPath.c_str(), kChinesePanelFontSize, nullptr,
                    glyphRanges);
                if (g_chineseFont != nullptr) {
                    Runtime::Log("Loaded Simplified Chinese panel font: " +
                                 fontPath);
                }
            }
            if (g_chineseFont == nullptr) {
                Runtime::Log(
                    "No usable Simplified Chinese system font was found.");
            }
        }
    }

    const bool built = g_originalImFontAtlasBuild(atlas);
    if (built && Runtime::UseSimplifiedChinese() &&
        g_chineseFont == nullptr) {
        g_chineseFont = FindChineseFontInAtlas(atlas);
    }
    return built;
}

ImFont* ResolveChinesePanelFont() {
    if (!Runtime::UseSimplifiedChinese()) {
        return nullptr;
    }

    ImGuiIOPrefix* const io =
        g_getImGuiIo != nullptr ? g_getImGuiIo() : nullptr;
    ImFontAtlasPrefix* const atlas = io != nullptr ? io->fonts : nullptr;
    if (atlas == nullptr) {
        return nullptr;
    }

    if (g_chineseFontAtlas != atlas) {
        g_chineseFontAtlas = atlas;
        g_chineseFont = nullptr;
    }
    if (g_chineseFont == nullptr) {
        g_chineseFont = FindChineseFontInAtlas(atlas);
    }
    if (g_chineseFont == nullptr && !g_chineseFontMissingLogged) {
        g_chineseFontMissingLogged = true;
        Runtime::Log(
            "Simplified Chinese panel font is unavailable in the active atlas.");
    }
    return g_chineseFont;
}

// Rough width estimate for a UTF-8 row drawn with the panel font: CJK glyphs are
// full-width, ASCII roughly half. Only used to keep the two columns snug.
// The panel text is drawn with the game's own ImGui font, so one glyph is about
// as wide as the current ImGui font height. Reading that height is a single
// global read; it is guarded because an early frame may not have a context yet.
// The 42 save-file trinket ids, in save order, with their vanilla slot cost.
struct TrinketEntry {
    const char* id;
    int cost;
};

constexpr std::array<TrinketEntry, 42> kTrinketTable{{
    {"GLIDE_STATIC", 40},       {"HEAL_GROUND", 40},
    {"HOOK_SLASH", 40},         {"ALEXANDERS_FATE", 30},
    {"CARLO_HOOK", 30},         {"DECOY", 30},
    {"ORB_BLOCK", 30},          {"PACIFIC", 30},
    {"SCRAP_ATTACK", 30},       {"TURBO_GLIDE", 30},
    {"VAMPIRE", 30},            {"BERSERKER", 20},
    {"BETTER_DODGE", 20},       {"BIG_ENERGY_DRAIN", 20},
    {"COUNTER_ATTACK", 20},     {"DOUBLE_DAMAGES", 20},
    {"ENERGY_EMPTY_ATTACK", 20}, {"FOUNTAIN_OVERLOAD", 20},
    {"GLIDE_BERSERKER", 20},    {"GOO_REVENGE", 20},
    {"HEAVY_ATTACK", 20},       {"HOOK_BERSERKER", 20},
    {"LAST_CHANCE", 20},        {"SHIELD_INC", 20},
    {"SPIDER_BERSERKER", 20},   {"STAGGER_ATTACK", 20},
    {"ANALYZER", 5},            {"FAST_RECOVERY", 5},
    {"KINETIC_CONVERSION", 5},  {"LOOT_SUPER_SCRAPS", 10},
    {"MAINTENANCE_EXPERT", 10}, {"MORE_SCRAPS", 10},
    {"ORB_RECOVERY", 10},       {"QUICK_RECHARGE", 10},
    {"KURO_CHARM", -5},         {"LESS_SCRAPS", -5},
    {"SHIELD_DEC", -15},        {"SLOW_ENERGY", -15},
    {"DAREDEVIL", -25},         {"GLASS_CANNON", -35},
    {"DRY_FOUNTAINS", -15},     {"HUD", 5},
}};

struct TrinketIdStorage {
    char text[40];
    GameString string;
};
std::array<TrinketIdStorage, 42> g_trinketIds;
bool g_trinketIdsReady = false;

void EnsureTrinketIds() {
    if (g_trinketIdsReady) {
        return;
    }
    for (std::size_t index = 0; index < kTrinketTable.size(); ++index) {
        std::snprintf(g_trinketIds[index].text,
                      sizeof(g_trinketIds[index].text), "TRINKET:%s",
                      kTrinketTable[index].id);
        g_trinketIds[index].string.data = g_trinketIds[index].text;
        g_trinketIds[index].string.size = static_cast<std::uint32_t>(
            std::strlen(g_trinketIds[index].text));
        g_trinketIds[index].string.isStatic = 1;
    }
    g_trinketIdsReady = true;
}

bool IsTrinketEquipped(std::size_t index) {
    if (g_originalMioHasTrinketEquiped == nullptr || g_mio == nullptr ||
        index >= g_trinketIds.size()) {
        return false;
    }
    return g_originalMioHasTrinketEquiped(g_mio, g_trinketIds[index].string);
}

// Equip / unequip through the game's own entry points, so slot rules, the active
// set refresh and the save data stay consistent; only the "must be at a tune
// station" UI gate is bypassed.
void ToggleTrinket(std::size_t index) {
    EnsureTrinketIds();
    if (index >= kTrinketTable.size() || g_mio == nullptr) {
        return;
    }
    if (IsTrinketEquipped(index)) {
        if (g_unequipTrinket != nullptr) {
            g_unequipTrinket(g_mio, g_trinketIds[index].string);
            Runtime::Log(std::string("Unequipped ") + kTrinketTable[index].id);
        }
    } else if (g_equipTrinket != nullptr) {
        g_equipTrinket(g_mio, g_trinketIds[index].string);
        Runtime::Log(std::string("Equipped ") + kTrinketTable[index].id);
    }
}

void DrawLoadoutEditor(ImDrawList* drawList, ImFont* panelFont,
                       const ImVec2& workPosition, const ImVec2& workSize) {
    EnsureTrinketIds();
    constexpr std::size_t columns = 2;
    constexpr std::size_t rowsPerColumn = 21;
    constexpr float rowStep = 24.0F;
    constexpr float margin = 16.0F;
    constexpr float padding = 12.0F;
    constexpr float columnWidth = 250.0F;

    const float panelWidth =
        (padding * 2.0F) + columnWidth * static_cast<float>(columns);
    const float panelHeight = 58.0F + rowStep * static_cast<float>(rowsPerColumn);
    if (workSize.x < panelWidth + margin * 2.0F ||
        workSize.y < panelHeight + margin * 2.0F) {
        return;
    }

    const float panelX = workPosition.x + margin;
    const float panelY = workPosition.y + margin;
    g_addRectFilled(drawList, ImVec2{panelX, panelY},
                    ImVec2{panelX + panelWidth, panelY + panelHeight},
                    ImColor(8, 12, 20, 236), 8.0F, 0);

    const auto addText = [drawList, panelFont](float x, float y,
                                               std::uint32_t color,
                                               const char* text) {
        const ImVec2 position{x, y};
        if (panelFont != nullptr && g_addTextWithFont != nullptr) {
            g_addTextWithFont(drawList, panelFont, kChinesePanelFontSize,
                              position, color, text, nullptr, 0.0F, nullptr);
        } else {
            g_addText(drawList, position, color, text, nullptr);
        }
    };

    constexpr std::uint32_t titleColor = ImColor(125, 211, 252);
    constexpr std::uint32_t equippedColor = ImColor(74, 222, 128);
    constexpr std::uint32_t idleColor = ImColor(203, 213, 225);
    constexpr std::uint32_t highlightColor = ImColor(37, 99, 235, 180);

    int usedSlots = 0;
    for (std::size_t index = 0; index < kTrinketTable.size(); ++index) {
        if (IsTrinketEquipped(index)) {
            usedSlots += kTrinketTable[index].cost;
        }
    }

    char header[128]{};
    std::snprintf(header, sizeof(header),
                  "护符装卸  Ctrl+4 关闭  已用槽位: %d", usedSlots);
    addText(panelX + padding, panelY + 10.0F, titleColor, header);
    addText(panelX + padding, panelY + 32.0F, idleColor,
            "方向键选择   Enter 装备/卸下");

    const int clampedIndex = (std::max)(0, (std::min)(g_loadoutIndex, 41));
    const std::size_t selectedColumn =
        static_cast<std::size_t>(clampedIndex) / rowsPerColumn;
    const std::size_t selectedRow =
        static_cast<std::size_t>(clampedIndex) % rowsPerColumn;

    g_addRectFilled(
        drawList,
        ImVec2{panelX + padding - 6.0F,
               panelY + 56.0F + rowStep * static_cast<float>(selectedRow) - 2.0F},
        ImVec2{panelX + padding + columnWidth,
               panelY + 56.0F + rowStep * static_cast<float>(selectedRow + 1) -
                   2.0F},
        highlightColor, 4.0F, 0);

    char line[96]{};
    for (std::size_t index = 0; index < kTrinketTable.size(); ++index) {
        const std::size_t column = index / rowsPerColumn;
        if (column >= columns) {
            continue;
        }
        const std::size_t row = index % rowsPerColumn;
        const bool equipped = IsTrinketEquipped(index);
        std::snprintf(line, sizeof(line), "%s %s (%+d)",
                      equipped ? "[x]" : "[ ]", kTrinketTable[index].id,
                      kTrinketTable[index].cost);
        addText(panelX + padding + columnWidth * static_cast<float>(column),
                panelY + 56.0F + rowStep * static_cast<float>(row),
                equipped ? equippedColor : idleColor, line);
    }
}

void DrawLoadoutOverlay() {
    if (!g_loadoutEditorOpen || g_getForegroundDrawList == nullptr ||
        g_addRectFilled == nullptr || g_addText == nullptr ||
        g_getMainViewport == nullptr) {
        return;
    }
    ImDrawList* drawList = g_getForegroundDrawList();
    ImGuiViewportPrefix* viewport = g_getMainViewport();
    if (drawList == nullptr || viewport == nullptr) {
        return;
    }
    if (!std::isfinite(viewport->workPosition.x) ||
        !std::isfinite(viewport->workSize.x)) {
        return;
    }
    ImFont* const panelFont =
        Runtime::UseSimplifiedChinese() ? ResolveChinesePanelFont() : nullptr;
    DrawLoadoutEditor(drawList, panelFont, viewport->workPosition,
                      viewport->workSize);
}

float CurrentGlyphWidth() {
    static bool disabled = false;
    static float cached = 0.0F;
    if (cached > 0.0F) {
        return cached;
    }
    if (disabled || g_getFontSize == nullptr) {
        return kPanelGlyphFallback;
    }
    float size = 0.0F;
    __try {
        size = g_getFontSize();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        size = 0.0F;
        disabled = true;
    }
    if (!std::isfinite(size) || size < 8.0F || size > 48.0F) {
        return kPanelGlyphFallback;
    }
    cached = size;
    return cached;
}

float EstimateRowWidth(const std::string& text) {
    const float glyphWidth = CurrentGlyphWidth();
    float width = 0.0F;
    for (std::size_t index = 0; index < text.size();) {
        const unsigned char lead = static_cast<unsigned char>(text[index]);
        if (lead < 0x80) {
            width += glyphWidth * 0.55F;
            ++index;
        } else {
            width += glyphWidth;
            index += (lead >= 0xF0) ? 4 : ((lead >= 0xE0) ? 3 : 2);
        }
    }
    return width;
}

float WidestRow(const std::string* rows, std::size_t count) {
    float widest = 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        widest = (std::max)(widest, EstimateRowWidth(rows[index]));
    }
    return widest;
}

void DrawPanel() {
    // Give the game a couple of seconds to finish building its ImGui atlas before
    // touching font metrics.
    static std::uint32_t warmupFrames = 0;
    if (++warmupFrames < 120) {
        return;
    }
    if (!Runtime::overlayVisible.load(std::memory_order_relaxed) ||
        g_getForegroundDrawList == nullptr || g_addRectFilled == nullptr ||
        g_addText == nullptr || g_getMainViewport == nullptr) {
        return;
    }

    ImDrawList* drawList = g_getForegroundDrawList();
    ImGuiViewportPrefix* viewport = g_getMainViewport();
    if (drawList == nullptr || viewport == nullptr) {
        return;
    }

    const ImVec2 workPosition = viewport->workPosition;
    const ImVec2 workSize = viewport->workSize;
    if (!std::isfinite(workPosition.x) || !std::isfinite(workPosition.y) ||
        !std::isfinite(workSize.x) || !std::isfinite(workSize.y) ||
        workSize.x <= 0.0F || workSize.y <= 0.0F) {
        return;
    }

    const bool useChinese = Runtime::UseSimplifiedChinese();
    const char* const enabledLabel = useChinese ? "开" : "ON";
    const char* const disabledLabel = useChinese ? "关" : "OFF";

    const bool noHit = Runtime::noHit.load(std::memory_order_relaxed);
    const bool zeroDamage =
        Runtime::zeroDamage.load(std::memory_order_relaxed);
    const bool infiniteJump =
        Runtime::infiniteDoubleJump.load(std::memory_order_relaxed);
    const bool zeroEnergy =
        Runtime::zeroEnergyCost.load(std::memory_order_relaxed);
    const bool ignoreWind =
        Runtime::ignoreWind.load(std::memory_order_relaxed);
    const bool ignoreIce =
        Runtime::ignoreIce.load(std::memory_order_relaxed);
    const std::uint32_t multiplierIndex = CurrentDamageMultiplierIndex();
    const std::uint32_t moneyIndex = CurrentMoneyMultiplierIndex();
    const bool reducedCharmCost =
        Runtime::reducedCharmCost.load(std::memory_order_relaxed);
    const bool forceSelfAwarenessHud =
        Runtime::forceSelfAwarenessHud.load(std::memory_order_relaxed);
    const bool liveMapReveal =
        Runtime::liveMapReveal.load(std::memory_order_relaxed);
    const bool liveMapAvailable = g_revealExploredFog != nullptr;

    std::array<std::string, 10> leftRows;
    std::array<std::string, 6> rightRows;
    char buffer[192]{};

    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "1  忽略受伤判定：%s"
                             : "1  Ignore hit detection: %s",
                  noHit ? enabledLabel : disabledLabel);
    leftRows[0] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "2  不会受到伤害：%s"
                             : "2  Zero incoming combat damage: %s",
                  zeroDamage ? enabledLabel : disabledLabel);
    leftRows[1] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "3  无限二段跳：%s"
                             : "3  Infinite double jump: %s",
                  infiniteJump ? enabledLabel : disabledLabel);
    leftRows[2] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "4  能量消耗为 0：%s"
                             : "4  Zero energy cost: %s",
                  zeroEnergy ? enabledLabel : disabledLabel);
    leftRows[3] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "5  调整伤害倍率：%s"
                             : "5  Outgoing damage: %s",
                  kOutgoingDamageMultiplierLabels[multiplierIndex]);
    leftRows[4] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "6  忽略风力影响：%s"
                             : "6  Ignore wind: %s",
                  ignoreWind ? enabledLabel : disabledLabel);
    leftRows[5] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "7  忽略冰面影响：%s"
                             : "7  Ignore ice surfaces: %s",
                  ignoreIce ? enabledLabel : disabledLabel);
    leftRows[6] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "8  调整金钱倍率：%s"
                             : "8  Money multiplier: %s",
                  kMoneyMultiplierLabels[moneyIndex]);
    leftRows[7] = buffer;

    if (g_stablePointHoldProgress > 0.0F) {
        const int percentage = static_cast<int>(
            std::lround(g_stablePointHoldProgress * 100.0F));
        std::snprintf(buffer, sizeof(buffer),
                      useChinese ? "9  长按重置（扣全部血量）：%d%%"
                                 : "9  Hold to reset (all shields): %d%%",
                      percentage);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%s",
                      useChinese ? "9  长按重置（扣全部血量）：就绪"
                                 : "9  Hold to reset (all shields): ready");
    }
    leftRows[8] = buffer;

    std::snprintf(buffer, sizeof(buffer), "%s",
                  useChinese ? "0  隐藏/显示面板" : "0  Hide/show panel");
    leftRows[9] = buffer;

    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "Ctrl+0  护符槽位消耗 /5：%s"
                             : "Ctrl+0  Charm slot cost /5: %s",
                  reducedCharmCost ? enabledLabel : disabledLabel);
    rightRows[0] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "Ctrl+1  自我意识常驻：%s"
                             : "Ctrl+1  Self-Awareness HUD: %s",
                  forceSelfAwarenessHud ? enabledLabel : disabledLabel);
    rightRows[1] = buffer;
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "Ctrl+2  自动更新地图：%s"
                             : "Ctrl+2  Auto map update: %s",
                  !liveMapAvailable ? "N/A"
                                    : (liveMapReveal ? enabledLabel
                                                     : disabledLabel));
    rightRows[2] = buffer;
    std::snprintf(buffer, sizeof(buffer), "%s",
                  useChinese ? "Ctrl+3  传送（原生传送图）"
                             : "Ctrl+3  Travel (native map)");
    rightRows[3] = buffer;
    const bool forceAnalyzerHud =
        Runtime::forceAnalyzerHud.load(std::memory_order_relaxed);
    const bool forceTrinketEdit =
        Runtime::forceTrinketEdit.load(std::memory_order_relaxed);
    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "Ctrl+5  敌人血量常驻：%s"
                             : "Ctrl+5  Enemy health bars: %s",
                  forceAnalyzerHud ? enabledLabel : disabledLabel);
    rightRows[4] = buffer;

    std::snprintf(buffer, sizeof(buffer),
                  useChinese ? "Ctrl+6  任意位置编辑护符：%s"
                             : "Ctrl+6  Edit trinkets anywhere: %s",
                  g_trinketEditGate == nullptr
                      ? "N/A"
                      : (forceTrinketEdit ? enabledLabel : disabledLabel));
    rightRows[5] = buffer;

    ImFont* const panelFont =
        useChinese ? ResolveChinesePanelFont() : nullptr;
    const float leftWidth = WidestRow(leftRows.data(), leftRows.size());
    const float rightWidth = WidestRow(rightRows.data(), rightRows.size());

    constexpr float margin = 16.0F;
    constexpr float padding = 14.0F;
    constexpr float columnGap = 24.0F;
    constexpr float rowStep = 26.0F;

    const float desiredWidth =
        (padding * 2.0F) + leftWidth + columnGap + rightWidth;
    const float availableWidth = workSize.x - (margin * 2.0F);
    const float panelWidth = (std::min)(desiredWidth, availableWidth);
    const bool twoColumns = panelWidth >= desiredWidth - 1.0F;

    const float leftBlockHeight = rowStep * static_cast<float>(leftRows.size());
    const float rightBlockHeight =
        rowStep * static_cast<float>(rightRows.size());
    const float panelHeight =
        twoColumns ? (std::max)(leftBlockHeight, rightBlockHeight) + 56.0F
                   : leftBlockHeight + rightBlockHeight + 82.0F;
    if (panelWidth < 240.0F ||
        workSize.y < panelHeight + (margin * 2.0F)) {
        return;
    }

    const float panelX = (std::max)(
        workPosition.x + margin,
        workPosition.x + workSize.x - panelWidth - margin);
    const float panelY = workPosition.y + margin;
    const ImVec2 panelMinimum{panelX, panelY};
    const ImVec2 panelMaximum{panelX + panelWidth, panelY + panelHeight};
    g_addRectFilled(drawList, panelMinimum, panelMaximum,
                    ImColor(12, 16, 24, 224), 8.0F, 0);

    const auto addLineAt = [drawList, panelY, panelFont](
                               float x, float relativeY, std::uint32_t color,
                               const char* text) {
        const ImVec2 position{x, panelY + relativeY};
        if (panelFont != nullptr && g_addTextWithFont != nullptr) {
            g_addTextWithFont(drawList, panelFont, kChinesePanelFontSize,
                              position, color, text, nullptr, 0.0F, nullptr);
        } else {
            g_addText(drawList, position, color, text, nullptr);
        }
    };

    constexpr std::uint32_t titleColor = ImColor(125, 211, 252);
    constexpr std::uint32_t enabledColor = ImColor(74, 222, 128);
    constexpr std::uint32_t disabledColor = ImColor(203, 213, 225);
    constexpr std::uint32_t warningColor = ImColor(251, 191, 36);

    const float leftX = panelX + padding;
    const float leftY = 40.0F;
    const float wantedRightX = leftX + leftWidth + columnGap;
    const float maxRightX = panelX + panelWidth - padding - rightWidth;
    const float rightX =
        twoColumns ? (std::min)(wantedRightX, maxRightX) : leftX;
    const float rightY =
        twoColumns ? leftY : (leftY + leftBlockHeight + 8.0F);

    addLineAt(leftX, 12.0F, titleColor, "MIO QoL Mod by fiufa");

    const std::array<std::uint32_t, 10> leftColors{
        noHit ? enabledColor : disabledColor,
        zeroDamage ? enabledColor : disabledColor,
        infiniteJump ? enabledColor : disabledColor,
        zeroEnergy ? enabledColor : disabledColor,
        multiplierIndex == 1 ? disabledColor : enabledColor,
        ignoreWind ? enabledColor : disabledColor,
        ignoreIce ? enabledColor : disabledColor,
        moneyIndex == 0 ? disabledColor : enabledColor,
        g_stablePointHoldProgress > 0.0F ? warningColor : disabledColor,
        enabledColor,
    };
    for (std::size_t index = 0; index < leftRows.size(); ++index) {
        addLineAt(leftX, leftY + rowStep * static_cast<float>(index),
                  leftColors[index], leftRows[index].c_str());
    }

    const std::array<std::uint32_t, 6> rightColors{
        reducedCharmCost ? enabledColor : disabledColor,
        forceSelfAwarenessHud ? enabledColor : disabledColor,
        liveMapAvailable && liveMapReveal ? enabledColor : disabledColor,
        disabledColor,
        forceAnalyzerHud ? enabledColor : disabledColor,
        forceTrinketEdit ? enabledColor : disabledColor,
    };
    for (std::size_t index = 0; index < rightRows.size(); ++index) {
        addLineAt(rightX, rightY + rowStep * static_cast<float>(index),
                  rightColors[index], rightRows[index].c_str());
    }

    if (noHit && zeroDamage) {
        addLineAt(leftX, panelHeight - 28.0F, warningColor,
                  useChinese
                      ? "提示：忽略受伤判定优先于战斗伤害为 0。"
                      : "Note: ignore hit detection takes priority over zero damage.");
    }
}

void __fastcall HookMapUpdateGameplay() {
    ServicePendingTravelMenu();
    if (g_game != nullptr) {
        __try {
            const auto* game = static_cast<const std::uint8_t*>(g_game);
            const int state = *reinterpret_cast<const int*>(
                game + kGameFastTravelOffset + kFastTravelStateOffset);
            if (state != g_lastTravelState) {
                char line[80]{};
                std::snprintf(line, sizeof(line), "travel: state %d -> %d",
                              g_lastTravelState, state);
                Runtime::Breadcrumb(line);
                Runtime::AppendDiagnostic(line);
                g_lastTravelState = state;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (g_revealExploredFog != nullptr && g_game != nullptr &&
        Runtime::liveMapReveal.load(std::memory_order_relaxed) &&
        Runtime::hooksReady.load(std::memory_order_relaxed)) {
        g_revealExploredFog(g_game);
    }
    g_originalMapUpdateGameplay();
}

void HookImGuiRender() {
    HandleHotkeys();
    DrawPanel();
    if (kEnableLoadoutEditor && g_loadoutEditorOpen) {
        DrawLoadoutOverlay();
    }
    LogDiagnostics();
    g_originalImGuiRender();
}

bool ValidateGameImage(HMODULE game, std::size_t& imageSize) {
    const auto* base = reinterpret_cast<const std::uint8_t*>(game);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        base + static_cast<std::size_t>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.TimeDateStamp != 0x699C409F ||
        nt->OptionalHeader.SizeOfImage != 0x02904000) {
        return false;
    }
    imageSize = nt->OptionalHeader.SizeOfImage;
    return true;
}

std::uint8_t* ResolveCodePatchByte(HMODULE game, std::size_t imageSize,
                                   std::uintptr_t rva,
                                   std::uint8_t expected,
                                   const char* label) {
    if (rva >= imageSize) {
        Runtime::Log(std::string("Code patch RVA is outside mio.exe: ") +
                     label);
        return nullptr;
    }
    auto* address = reinterpret_cast<std::uint8_t*>(game) + rva;
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info) ||
        info.State != MEM_COMMIT || info.AllocationBase != game ||
        (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
        *address != expected) {
        Runtime::Log(std::string("Code patch signature mismatch: ") + label);
        return nullptr;
    }
    const DWORD protection = info.Protect & 0xFF;
    const bool executable = protection == PAGE_EXECUTE ||
                            protection == PAGE_EXECUTE_READ ||
                            protection == PAGE_EXECUTE_READWRITE ||
                            protection == PAGE_EXECUTE_WRITECOPY;
    if (!executable) {
        Runtime::Log(std::string("Code patch target is not executable: ") +
                     label);
        return nullptr;
    }
    return address;
}

// Resolves a code patch site whose original bytes are known exactly.
template <std::size_t N>
std::uint8_t* ResolveCodePatchBytes(HMODULE game, std::size_t imageSize,
                                    std::uintptr_t rva,
                                    const std::array<std::uint8_t, N>& original,
                                    const char* label) {
    if (rva >= imageSize || N > imageSize - rva) {
        Runtime::Log(std::string("Code patch RVA is outside mio.exe: ") + label);
        return nullptr;
    }
    auto* address = reinterpret_cast<std::uint8_t*>(game) + rva;
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info) ||
        info.State != MEM_COMMIT || info.AllocationBase != game ||
        (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
        std::memcmp(address, original.data(), N) != 0) {
        Runtime::Log(std::string("Code patch signature mismatch: ") + label);
        return nullptr;
    }
    const DWORD protection = info.Protect & 0xFF;
    const bool executable = protection == PAGE_EXECUTE ||
                            protection == PAGE_EXECUTE_READ ||
                            protection == PAGE_EXECUTE_READWRITE ||
                            protection == PAGE_EXECUTE_WRITECOPY;
    if (!executable) {
        Runtime::Log(std::string("Code patch target is not executable: ") +
                     label);
        return nullptr;
    }
    return address;
}

template <std::size_t N>
void* ResolveAndValidate(GetMethodOffsetFn getMethodOffset, HMODULE game,
                         std::size_t imageSize, const char* method,
                         std::uintptr_t expectedRva,
                         const std::array<std::uint8_t, N>& signature) {
    const std::uintptr_t rva = getMethodOffset(method);
    if (rva != expectedRva || rva > imageSize || N > imageSize - rva) {
        Runtime::Log(std::string("Unsupported method RVA for: ") + method);
        return nullptr;
    }

    auto* address = reinterpret_cast<std::uint8_t*>(game) + rva;
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info) ||
        info.State != MEM_COMMIT || info.AllocationBase != game ||
        (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
        Runtime::Log(std::string("Invalid method memory for: ") + method);
        return nullptr;
    }
    const auto* regionEnd = static_cast<const std::uint8_t*>(info.BaseAddress) +
                            info.RegionSize;
    if (address + N > regionEnd) {
        Runtime::Log(std::string("Method signature crosses a memory region: ") +
                     method);
        return nullptr;
    }

    const DWORD protection = info.Protect & 0xFF;
    const bool executable = protection == PAGE_EXECUTE ||
                            protection == PAGE_EXECUTE_READ ||
                            protection == PAGE_EXECUTE_READWRITE ||
                            protection == PAGE_EXECUTE_WRITECOPY;
    if (!executable || std::memcmp(address, signature.data(), N) != 0) {
        Runtime::Log(std::string("Method signature mismatch for: ") + method);
        return nullptr;
    }
    return address;
}

int __fastcall HookTrinketSlotCost(const GameString& trinket) {
    const int originalCost = g_originalTrinketSlotCost(trinket);
    return Runtime::reducedCharmCost.load(std::memory_order_relaxed)
               ? originalCost / 5
               : originalCost;
}

bool ForceSelfAwarenessHud() {
    return Runtime::forceSelfAwarenessHud.load(std::memory_order_relaxed);
}

bool ForceAnalyzerHud() {
    return Runtime::forceAnalyzerHud.load(std::memory_order_relaxed);
}

// The game queries a trinket with either the bare id ("ANALYZER") or the
// equipped form ("TRINKET:ANALYZER") depending on the call site - for example
// Game::update_analyzer uses the prefixed form with Mio::has_trinket. Accept
// both so every reader sees the same answer. 1 = Self-Awareness, 2 = Analyzer.
int ForcedTrinketKind(const GameString& trinket) {
    if (trinket.data == nullptr) {
        return 0;
    }
    const char* id = trinket.data;
    std::size_t size = trinket.size;
    if (size > 8 && std::memcmp(id, "TRINKET:", 8) == 0) {
        id += 8;
        size -= 8;
    }
    if (size == 3 && std::memcmp(id, "HUD", 3) == 0) {
        return 1;
    }
    if (size == 8 && std::memcmp(id, "ANALYZER", 8) == 0) {
        return 2;
    }
    return 0;
}

// Both question paths are answered, so every consumer of "is the HUD trinket
// present" sees the same answer: the active-set query (bare id) and the
// equipped query (prefixed id, the one Game::update_camera uses to fade
// Hud::opacity in). No other trinket id is affected and nothing is added to the
// loadout, so slot counts, menus and saves keep their vanilla values.
bool __fastcall HookMioHasTrinket(void* mio, const GameString& trinket) {
    if (g_originalMioHasTrinket(mio, trinket)) {
        return true;
    }
    const int kind = ForcedTrinketKind(trinket);
    if (kind == 1 && ForceSelfAwarenessHud()) {
        g_hudQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (kind == 2 && ForceAnalyzerHud()) {
        g_analyzerQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

bool __fastcall HookMioHasTrinketEquiped(void* mio, const GameString& trinket) {
    if (g_originalMioHasTrinketEquiped(mio, trinket)) {
        return true;
    }
    const int kind = ForcedTrinketKind(trinket);
    if (kind == 1 && ForceSelfAwarenessHud()) {
        g_hudQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (kind == 2 && ForceAnalyzerHud()) {
        g_analyzerQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

bool __fastcall HookMioHasTrinketSlow(void* mio, const GameString& trinket) {
    if (g_originalMioHasTrinketSlow(mio, trinket)) {
        return true;
    }
    const int kind = ForcedTrinketKind(trinket);
    if (kind == 1 && ForceSelfAwarenessHud()) {
        g_hudQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (kind == 2 && ForceAnalyzerHud()) {
        g_analyzerQueryHits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

// Reads Hud::opacity through the same chain Game::update_camera uses:
// game -> game.hud (TNode<Hud>) -> payload at +0x78 -> float at +0x10.
// Read-only diagnostics: dump the fast-travel table. No game state is written.
void ProbeTravelMap() {
    if (g_game == nullptr) {
        Runtime::AppendDiagnostic("travel: game pointer is null");
        return;
    }
    char line[256]{};
    __try {
        const auto* game = static_cast<const std::uint8_t*>(g_game);
        const int fastTravelState =
            *reinterpret_cast<const int*>(game + kGameFastTravelOffset +
                                          kFastTravelStateOffset);
        void* const node =
            *reinterpret_cast<void* const*>(game + kGameTravelMapOffset);
        std::snprintf(line, sizeof(line),
                      "travel: state=%d node=%p", fastTravelState, node);
        Runtime::AppendDiagnostic(line);
        if (node == nullptr) {
            return;
        }
        const auto* map = *reinterpret_cast<const std::uint8_t* const*>(
            static_cast<const std::uint8_t*>(node) + kTravelNodePayloadOffset);
        std::snprintf(line, sizeof(line), "travel: payload=%p", map);
        Runtime::AppendDiagnostic(line);
        if (map == nullptr) {
            return;
        }
        const int initialized = *reinterpret_cast<const std::uint8_t*>(
            map + kTravelMapInitializedOffset);
        const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
            map + kTravelMapCheckpointsOffset);
        const std::uint32_t capacity =
            *reinterpret_cast<const std::uint32_t*>(
                map + kTravelMapCheckpointsOffset + 4);
        const void* const data =
            *reinterpret_cast<void* const*>(map + kTravelMapCheckpointsOffset + 8);
        std::snprintf(line, sizeof(line),
                      "travel: initialized=%d count=%u capacity=%u data=%p",
                      initialized, count, capacity, data);
        Runtime::AppendDiagnostic(line);
        if (data == nullptr || count == 0 || count > 4096) {
            return;
        }
        const auto* base = static_cast<const std::uint8_t*>(data);
        const std::uint32_t shown = count < 40 ? count : 40;
        for (std::uint32_t index = 0; index < shown; ++index) {
            const std::uint8_t* entry =
                base + (static_cast<std::size_t>(index) *
                        kTravelCheckpointStride);
            const char* id = *reinterpret_cast<const char* const*>(
                entry + kTravelCheckpointIdOffset);
            std::uint32_t idSize = *reinterpret_cast<const std::uint32_t*>(
                entry + kTravelCheckpointIdOffset + 8);
            if (id == nullptr) {
                id = "";
                idSize = 0;
            }
            if (idSize > 60) {
                idSize = 60;
            }
            const float* pos = reinterpret_cast<const float*>(
                entry + kTravelCheckpointWorldPosOffset);
            const void* gameObject = *reinterpret_cast<void* const*>(
                entry + kTravelCheckpointInGameObjectOffset);
            const int discovered = *reinterpret_cast<const std::uint8_t*>(
                entry + kTravelCheckpointDiscoveredOffset);
            const int canTravel = *reinterpret_cast<const std::uint8_t*>(
                entry + kTravelCheckpointCanTravelOffset);
            std::snprintf(line, sizeof(line),
                          "travel[%u] id=%.*s discovered=%d can=%d "
                          "pos=(%.1f,%.1f,%.1f) obj=%p",
                          index, static_cast<int>(idSize), id, discovered,
                          canTravel, static_cast<double>(pos[0]),
                          static_cast<double>(pos[1]),
                          static_cast<double>(pos[2]), gameObject);
            Runtime::AppendDiagnostic(line);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Runtime::AppendDiagnostic("travel: probe raised an exception");
    }
}

// Dumped into crash.log by the unhandled-exception filter.
void WriteCrashState(MioQol::Runtime::CrashEmitFn emit) {
    if (emit == nullptr) {
        return;
    }
    char line[200]{};
    std::snprintf(line, sizeof(line),
                  "flags hud=%d ana=%d edit=%d map=%d editor=%d",
                  ForceSelfAwarenessHud() ? 1 : 0, ForceAnalyzerHud() ? 1 : 0,
                  Runtime::forceTrinketEdit.load(std::memory_order_relaxed) ? 1
                                                                          : 0,
                  Runtime::liveMapReveal.load(std::memory_order_relaxed) ? 1 : 0,
                  g_loadoutEditorOpen ? 1 : 0);
    emit(line);
    if (g_game == nullptr) {
        emit("game=null");
        return;
    }
    __try {
        const auto* game = static_cast<const std::uint8_t*>(g_game);
        std::snprintf(line, sizeof(line), "menu current=%u next=%u",
                      *reinterpret_cast<const std::uint32_t*>(
                          game + kGameCurrentMenuOffset),
                      *reinterpret_cast<const std::uint32_t*>(
                          game + kGameNextMenuOffset));
        emit(line);
        const auto fastTravel = game + kGameFastTravelOffset;
        const float* dest =
            reinterpret_cast<const float*>(fastTravel + 12);
        std::snprintf(line, sizeof(line),
                      "fast_travel state=%d dest=(%.1f,%.1f,%.1f) "
                      "dest_checkpoint=%p start_checkpoint=%p id_size=%u",
                      *reinterpret_cast<const int*>(fastTravel +
                                                    kFastTravelStateOffset),
                      static_cast<double>(dest[0]),
                      static_cast<double>(dest[1]),
                      static_cast<double>(dest[2]),
                      *reinterpret_cast<void* const*>(fastTravel + 0x20),
                      *reinterpret_cast<void* const*>(fastTravel + 0x18),
                      *reinterpret_cast<const std::uint32_t*>(fastTravel + 0x28 + 8));
        emit(line);
        void* const travelNode =
            *reinterpret_cast<void* const*>(game + kGameTravelMapOffset);
        std::snprintf(line, sizeof(line), "travel_map node=%p", travelNode);
        emit(line);
        if (travelNode != nullptr) {
            const auto* map = *reinterpret_cast<const std::uint8_t* const*>(
                static_cast<const std::uint8_t*>(travelNode) +
                kTravelNodePayloadOffset);
            std::snprintf(line, sizeof(line),
                          "travel_map payload=%p initialized=%d count=%u",
                          map, map != nullptr
                                   ? *reinterpret_cast<const std::uint8_t*>(
                                         map + kTravelMapInitializedOffset)
                                   : -1,
                          map != nullptr
                              ? *reinterpret_cast<const std::uint32_t*>(
                                    map + kTravelMapCheckpointsOffset)
                              : 0U);
            emit(line);
        }
        std::snprintf(line, sizeof(line), "checkpoint state=%d node=%p",
                      *reinterpret_cast<const int*>(game + 0x1528),
                      *reinterpret_cast<void* const*>(game + 0x1530));
        emit(line);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        emit("state dump raised an exception");
    }
}

float CurrentHudOpacity() {
    HMODULE game = GetModuleHandleW(nullptr);
    if (game == nullptr) {
        return -1.0F;
    }
    const auto* gameBytes = reinterpret_cast<const std::uint8_t*>(game) + kGameRva;
    void* const hudNode =
        *reinterpret_cast<void* const*>(gameBytes + kGameHudOffset);
    if (hudNode == nullptr) {
        return -1.0F;
    }
    void* const hud = *reinterpret_cast<void* const*>(
        static_cast<const std::uint8_t*>(hudNode) + kHudNodePayloadOffset);
    if (hud == nullptr) {
        return -1.0F;
    }
    const float opacity = *reinterpret_cast<const float*>(
        static_cast<const std::uint8_t*>(hud) + kHudOpacityOffset);
    if (!std::isfinite(opacity) || opacity < -1.0F || opacity > 4.0F) {
        return -1.0F;
    }
    return opacity;
}

// Sample the HUD state for the first ~10 s so a failed test can be diagnosed
// from modconfig/mio-qol/diagnostic.log instead of another blind rebuild.
void LogDiagnostics() {
    static std::uint32_t frame = 0;
    static std::uint32_t samples = 0;
    if (samples >= 60 || (++frame % 300) != 0) {
        return;
    }
    ++samples;
    char line[256]{};
    std::snprintf(line, sizeof(line),
                  "diag sample=%u hooksReady=%d slow=%d forceHud=%d forceAna=%d "
                  "hudHits=%u anaHits=%u",
                  samples,
                  Runtime::hooksReady.load(std::memory_order_relaxed) ? 1 : 0,
                  g_originalMioHasTrinketSlow != nullptr ? 1 : 0,
                  ForceSelfAwarenessHud() ? 1 : 0,
                  ForceAnalyzerHud() ? 1 : 0,
                  g_hudQueryHits.load(std::memory_order_relaxed),
                  g_analyzerQueryHits.load(std::memory_order_relaxed));
    Runtime::AppendDiagnostic(line);
}

GameString* FindCharmDescriptionReplacement(const GameString& key) {
    if (key.data == nullptr || key.size == 0 || key.size > 128) {
        return nullptr;
    }

    const auto* replacement = CharmTexts::Find(
        std::string_view(key.data, key.size),
        Runtime::UseSimplifiedChinese());
    return const_cast<GameString*>(replacement);
}

GameString* __fastcall HookLocaTryTranslate(void* loca,
                                            const GameString& key) {
    if (auto* replacement = FindCharmDescriptionReplacement(key);
        replacement != nullptr) {
        return replacement;
    }
    return g_originalLocaTryTranslate(loca, key);
}

GameString* __fastcall HookLocaTranslate(void* loca, GameString* result,
                                         const GameString& key,
                                         std::uint32_t language,
                                         const GameString& fallback) {
    if (result != nullptr) {
        if (auto* replacement = FindCharmDescriptionReplacement(key);
            replacement != nullptr) {
            *result = *replacement;
            return result;
        }
    }
    return g_originalLocaTranslate(loca, result, key, language, fallback);
}

void __fastcall HookMioTakeDamage(void* mio, Vec3 hitDirection,
                                  const DamageInfo& info) {
    if (Runtime::noHit.load(std::memory_order_relaxed)) {
        return;
    }

    if (Runtime::zeroDamage.load(std::memory_order_relaxed)) {
        DamageInfo harmless = info;
        harmless.damage = 0.0F;
        harmless.flags |= kDamageFlagHarmless;
        harmless.flags &= ~kDamageFlagFinisher;
        g_originalMioTakeDamage(mio, hitDirection, harmless);
        return;
    }

    g_originalMioTakeDamage(mio, hitDirection, info);
}

void __fastcall HookMioTakePlatformDamage(void* mio, void* node,
                                          std::int32_t deathType,
                                          Vec3 position, Vec3 direction) {
    if (!g_allowForcedPlatformDamage &&
        Runtime::noHit.load(std::memory_order_relaxed)) {
        return;
    }
    g_originalMioTakePlatformDamage(mio, node, deathType, position, direction);
}

void TriggerStablePointReturn() {
    if (g_mio == nullptr || g_mioTakePlatformDamageSimple == nullptr) {
        Runtime::Log("Stable-point return is unavailable.");
        return;
    }

    void* const playerNode =
        *reinterpret_cast<void**>(g_mio + g_mioNodeOffset);
    if (playerNode == nullptr) {
        Runtime::Log("Stable-point return skipped: player node is missing.");
        return;
    }

    // The reset used to consume a single shield layer. Clear every layer first so
    // the same game path respawns Mio at the stable point with no protection left.
    if (g_shieldPointsOffset != 0) {
        auto* const mioBytes = static_cast<std::uint8_t*>(g_mio);
        *reinterpret_cast<std::int8_t*>(mioBytes + g_shieldPointsOffset) = 0;
        if (g_additionalShieldsOffset != 0) {
            *reinterpret_cast<std::int8_t*>(mioBytes + g_additionalShieldsOffset) =
                0;
        }
        Runtime::Log("Stable-point return consumes all shield layers.");
    }

    g_allowForcedPlatformDamage = true;
    g_mioTakePlatformDamageSimple(g_mio, playerNode);
    g_allowForcedPlatformDamage = false;
    Runtime::Log("Stable-point return triggered.");
}

void __fastcall HookUpdateJump(void* mio) {
    ClearIgnoredEnvironmentState(mio);
    if (mio != nullptr &&
        Runtime::infiniteDoubleJump.load(std::memory_order_relaxed)) {
        auto* bytes = static_cast<std::uint8_t*>(mio);
        const bool falling =
            *reinterpret_cast<const bool*>(bytes + g_fallingValueOffset);
        auto* remaining = reinterpret_cast<std::int32_t*>(
            bytes + g_jumpRemainingOffset);
        if (falling && *remaining == 0) {
            *remaining = 1;
        }
    }
    g_originalUpdateJump(mio);
}

void __fastcall HookUpdateCharge(void* mio) {
    if (mio == nullptr ||
        !Runtime::zeroEnergyCost.load(std::memory_order_relaxed)) {
        g_originalUpdateCharge(mio);
        return;
    }

    auto* bytes = static_cast<std::uint8_t*>(mio);
    auto* charge = reinterpret_cast<float*>(bytes + g_chargeValueOffset);
    const float originalCharge = *charge;
    if (!std::isfinite(originalCharge)) {
        g_originalUpdateCharge(mio);
        return;
    }

    const bool stealAtEntry =
        *reinterpret_cast<const bool*>(bytes + g_chargeStealThisFrameOffset);
    const float protectedCharge = (std::max)(originalCharge, 1.0F);
    if (!stealAtEntry && originalCharge < protectedCharge) {
        *charge = protectedCharge;
    }

    g_originalUpdateCharge(mio);

    const float updatedCharge = *charge;
    const bool wasStolen =
        *reinterpret_cast<const bool*>(bytes + g_chargeWasStolenOffset);
    if (!stealAtEntry && !wasStolen && std::isfinite(updatedCharge) &&
        updatedCharge < protectedCharge) {
        *charge = protectedCharge;
    }
}

void __fastcall HookUpdateHook(void* mio) {
    if (mio == nullptr ||
        !Runtime::zeroEnergyCost.load(std::memory_order_relaxed)) {
        g_originalUpdateHook(mio);
        return;
    }

    auto* bytes = static_cast<std::uint8_t*>(mio);
    auto* charge =
        reinterpret_cast<float*>(bytes + g_chargeValueOffset);
    const float originalCharge = *charge;
    if (!std::isfinite(originalCharge)) {
        g_originalUpdateHook(mio);
        return;
    }

    if (originalCharge < 1.0F) {
        *charge = 1.0F;
    }
    g_originalUpdateHook(mio);
    *charge = originalCharge;
}

void ClearIgnoredEnvironmentState(void* mio) {
    if (mio == nullptr) {
        return;
    }
    auto* bytes = static_cast<std::uint8_t*>(mio);
    if (Runtime::ignoreIce.load(std::memory_order_relaxed)) {
        auto* groundFlags = reinterpret_cast<std::uint32_t*>(
            bytes + g_groundFlagsOffset);
        *groundFlags &= ~std::uint32_t{4};
        std::memset(bytes + g_iceStateOffset, 0, 8);
    }
    if (Runtime::ignoreWind.load(std::memory_order_relaxed)) {
        std::memset(bytes + g_fanStateOffset, 0, 24);
    }
}

void __fastcall HookUpdateSpider(void* mio) {
    ClearIgnoredEnvironmentState(mio);
    g_originalUpdateSpider(mio);
    ClearIgnoredEnvironmentState(mio);
}

void __fastcall HookMioMovement(void* mio) {
    ClearIgnoredEnvironmentState(mio);
    g_originalMioMovement(mio);
    ClearIgnoredEnvironmentState(mio);
}

void __fastcall HookLootSpawn(const void* loot, Vec3 position,
                              std::int32_t cloudSize, Vec3 coinDirection,
                              std::uint32_t flags,
                              const GameString& from) {
    ++g_lootSpawnDepth;
    g_originalLootSpawn(loot, position, cloudSize, coinDirection, flags, from);
    --g_lootSpawnDepth;
}

void* __fastcall HookSpawnDeathCoinsFx(void* fxSystem, Vec3 position,
                                       std::uint32_t count,
                                       std::int32_t cloudSize) {
    if (g_lootSpawnDepth != 0) {
        const std::uint32_t index = CurrentMoneyMultiplierIndex();
        const std::uint64_t scaled =
            static_cast<std::uint64_t>(count) * kMoneyMultipliers[index];
        count = static_cast<std::uint32_t>((std::min)(
            scaled,
            static_cast<std::uint64_t>(
                (std::numeric_limits<std::uint32_t>::max)())));
    }
    return g_originalSpawnDeathCoinsFx(fxSystem, position, count, cloudSize);
}

bool IsPlayerNode(void* node, void* playerNode) {
    if (node == nullptr || playerNode == nullptr) {
        return false;
    }
    return node == playerNode || g_isDescendantOf(node, playerNode);
}

bool IsPlayerDamageSource(void* attackerNode, void* playerNode) {
    if (attackerNode == nullptr || g_getFighter == nullptr ||
        g_getRealDamageDealer == nullptr || g_combatSystem == nullptr) {
        return false;
    }

    FighterPrefix* fighter = g_getFighter(g_combatSystem, attackerNode);
    if (fighter == nullptr) {
        return IsPlayerNode(attackerNode, playerNode);
    }
    FighterPrefix* dealer = g_getRealDamageDealer(fighter);
    if (dealer == nullptr) {
        return false;
    }
    return IsPlayerNode(dealer->root, playerNode) ||
           IsPlayerNode(dealer->node, playerNode);
}

CombatHit* __fastcall HookPushCombatHit(CombatHitArray* hits,
                                        const CombatHit* value) {
    const std::uint32_t multiplierIndex = CurrentDamageMultiplierIndex();
    if (hits == nullptr || value == nullptr || hits != g_combatHits ||
        multiplierIndex == 1 || g_mio == nullptr ||
        g_isDescendantOf == nullptr) {
        return g_originalPushCombatHit(hits, value);
    }

    void* const playerNode =
        *reinterpret_cast<void**>(g_mio + g_mioNodeOffset);
    if (playerNode == nullptr ||
        IsPlayerNode(value->victimNode, playerNode) ||
        !IsPlayerDamageSource(value->attackerNode, playerNode)) {
        return g_originalPushCombatHit(hits, value);
    }

    CombatHit scaled;
    std::memcpy(&scaled, value, sizeof(scaled));
    const float multiplier = kOutgoingDamageMultipliers[multiplierIndex];
    if (std::isfinite(scaled.damage.modifier)) {
        const float result = scaled.damage.modifier * multiplier;
        if (std::isfinite(result)) {
            scaled.damage.modifier = result;
        }
    }
    return g_originalPushCombatHit(hits, &scaled);
}

bool CreateHook(void* target, void* detour, void** original,
                std::vector<void*>& created) {
    const MH_STATUS status = MH_CreateHook(target, detour, original);
    if (status != MH_OK) {
        Runtime::Log(std::string("MH_CreateHook failed: ") +
                     MH_StatusToString(status));
        return false;
    }
    created.push_back(target);
    return true;
}

MH_STATUS EnableHooks(const std::vector<void*>& targets) {
    std::size_t enabledCount = 0;
    for (void* target : targets) {
        const MH_STATUS status = MH_EnableHook(target);
        if (status != MH_OK) {
            while (enabledCount != 0) {
                --enabledCount;
                const MH_STATUS rollback =
                    MH_DisableHook(targets[enabledCount]);
                if (rollback != MH_OK) {
                    Runtime::Log(std::string("MH_DisableHook rollback failed: ") +
                                 MH_StatusToString(rollback));
                }
            }
            return status;
        }
        ++enabledCount;
    }
    return MH_OK;
}

void RemoveHooks(const std::vector<void*>& targets) {
    for (void* target : targets) {
        const MH_STATUS status = MH_RemoveHook(target);
        if (status != MH_OK) {
            Runtime::Log(std::string("MH_RemoveHook cleanup failed: ") +
                         MH_StatusToString(status));
        }
    }
}

} // namespace

bool Install() {
    HMODULE api = GetModuleHandleW(L"mio-modding-api.dll");
    HMODULE game = GetModuleHandleW(nullptr);
    if (api == nullptr || game == nullptr) {
        Runtime::SetHookError(
            L"MIO Modding API is missing; hooks are disabled.");
        Runtime::Log("MIO Modding API is not loaded.");
        return false;
    }

    std::size_t imageSize = 0;
    if (!ValidateGameImage(game, imageSize)) {
        Runtime::SetHookError(L"Unsupported mio.exe build; hooks are disabled.");
        Runtime::Log(
            "PE timestamp or image size does not match the supported build.");
        return false;
    }

    g_windForceSkipImmediate = ResolveCodePatchByte(
        game, imageSize, kWindForceSkipImmediateRva, 0x00,
        "wind-force gate immediate");
    for (std::size_t index = 0;
         index < kIceSurfaceMaskImmediateRvas.size(); ++index) {
        g_iceSurfaceMaskImmediates[index] = ResolveCodePatchByte(
            game, imageSize, kIceSurfaceMaskImmediateRvas[index], 0x04,
            "ice-surface mask immediate");
    }
    if (g_windForceSkipImmediate == nullptr ||
        g_iceSurfaceMaskImmediates[0] == nullptr ||
        g_iceSurfaceMaskImmediates[1] == nullptr) {
        Runtime::SetHookError(
            L"Environment patch points do not match; hooks are disabled.");
        return false;
    }

    const auto getMethodOffset = reinterpret_cast<GetMethodOffsetFn>(
        GetProcAddress(api, "GetMethodOffset"));
    const auto getStaticVariableOffset =
        reinterpret_cast<GetStaticVariableOffsetFn>(
            GetProcAddress(api, "GetStaticVariableOffset"));
    const auto getVariableOffset = reinterpret_cast<GetVariableOffsetFn>(
        GetProcAddress(api, "GetVariableOffset"));
    if (getMethodOffset == nullptr || getStaticVariableOffset == nullptr ||
        getVariableOffset == nullptr) {
        Runtime::SetHookError(
            L"Modding API exports are incompatible; hooks are disabled.");
        Runtime::Log("Required Modding API exports are missing.");
        return false;
    }

    const auto trinketTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kTrinketCostMethod, 0x62D840,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0x48});
    const auto locaTryTranslateTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kLocaTryTranslateMethod, 0x5B7470,
        std::array<std::uint8_t, 16>{0x56, 0x48, 0x83, 0xEC, 0x30, 0x83,
                                     0x79, 0x60, 0x00, 0x74, 0x26, 0x48,
                                     0x89, 0xCE, 0x48, 0x83});
    const auto locaTranslateTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kLocaTranslateMethod, 0x5B7510,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                     0x83, 0xEC, 0x48, 0x4D, 0x89, 0xC6,
                                     0x48, 0x89, 0xD6, 0x48});
    const auto damageTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioTakeDamageMethod, 0x9FA580,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0xF8});
    const auto platformDamageTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioTakePlatformDamageMethod,
        0x9FBFB0,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x54,
                                     0x56, 0x57, 0x53, 0x48, 0x81, 0xEC,
                                     0x58, 0x0C, 0x00, 0x00});
    const auto updateJumpTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUpdateJumpMethod, 0x9D02E0,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                     0x81, 0xEC, 0x98, 0x00, 0x00, 0x00,
                                     0x0F, 0x29, 0xB4, 0x24});
    const auto updateChargeTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUpdateChargeMethod, 0x9CF300,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x56, 0x57,
                                     0x55, 0x53, 0x48, 0x81, 0xEC, 0x88,
                                     0x00, 0x00, 0x00, 0x0F});
    const auto updateHookTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUpdateHookMethod, 0x9DCC00,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0x58});
    const auto updateSpiderTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUpdateSpiderMethod, 0x9D9BC0,
        std::array<std::uint8_t, 16>{0x80, 0x3D, 0x52, 0x97, 0x73, 0x00,
                                     0x00, 0x0F, 0x84, 0x03, 0x71, 0xFF,
                                     0xFF, 0xE9, 0x6E, 0xCD});
    const auto mioMovementTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioMovementMethod, 0x9EA150,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0x88});
    const auto simplePlatformDamageTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioTakePlatformDamageSimpleMethod,
        0x9FCA80,
        std::array<std::uint8_t, 16>{0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B,
                                     0x05, 0xBD, 0x59, 0x6B, 0x00, 0x48,
                                     0x31, 0xE0, 0x48, 0x89});
    const auto lootSpawnTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kLootSpawnMethod, 0x5E7270,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0xB8});
    const auto spawnDeathCoinsFxTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kSpawnDeathCoinsFxMethod, 0xAFC780,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0xE8});
    const auto pushCombatHitTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kPushCombatHitMethod, 0x351970,
        std::array<std::uint8_t, 16>{0x56, 0x57, 0x48, 0x83, 0xEC, 0x28,
                                     0x48, 0x89, 0xD6, 0x48, 0x89, 0xCF,
                                     0x8B, 0x11, 0x8B, 0x41});
    const auto getFighterTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetFighterMethod, 0xAD2F70,
        std::array<std::uint8_t, 16>{0x56, 0x48, 0x83, 0xEC, 0x30, 0x48,
                                     0x8B, 0x05, 0xCC, 0xF4, 0x5D, 0x00,
                                     0x48, 0x31, 0xE0, 0x48});
    const auto getRealDamageDealerTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetRealDamageDealerMethod,
        0x652480,
        std::array<std::uint8_t, 16>{0x56, 0x57, 0x48, 0x83, 0xEC, 0x28,
                                     0x48, 0x89, 0xCE, 0x48, 0x8B, 0x41,
                                     0x08, 0x48, 0x8B, 0x48});
    const auto isDescendantOfTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kIsDescendantOfMethod, 0x77C520,
        std::array<std::uint8_t, 16>{0x48, 0x39, 0xD1, 0x74, 0x23, 0x66,
                                     0x66, 0x2E, 0x0F, 0x1F, 0x84, 0x00,
                                     0x00, 0x00, 0x00, 0x00});
    const auto imGuiRenderTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kImGuiRenderMethod, 0x442C60,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x54,
                                     0x56, 0x57, 0x55, 0x53, 0x48, 0x81,
                                     0xEC, 0xB0, 0x00, 0x00});
    const auto foregroundDrawListTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetForegroundDrawListMethod,
        0x42FCC0,
        std::array<std::uint8_t, 16>{0x48, 0x8B, 0x05, 0xA9, 0x6D, 0xCB,
                                     0x00, 0x48, 0x8B, 0x80, 0x38, 0x1D,
                                     0x00, 0x00, 0x48, 0x8B});
    const auto mainViewportTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetMainViewportMethod, 0x4471B0,
        std::array<std::uint8_t, 16>{0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B,
                                     0x05, 0xB5, 0xF8, 0xC9, 0x00, 0x83,
                                     0xB8, 0x48, 0x1F, 0x00});
    const auto addRectFilledTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kAddRectFilledMethod, 0x494890,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x56, 0x57,
                                     0x53, 0x48, 0x83, 0xEC, 0x30, 0x41,
                                     0x81, 0xF9, 0x00, 0x00});
    const auto addTextTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kAddTextMethod, 0x496300,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                     0x83, 0xEC, 0x68, 0x48, 0x8B, 0x05,
                                     0x38, 0xC1, 0xC1, 0x00});
    const auto addTextWithFontTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kAddTextWithFontMethod, 0x495A00,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0x80, 0x00, 0x00,
                                     0x00, 0x0F, 0x29, 0x74});
    const auto imFontAtlasBuildTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kImFontAtlasBuildMethod, 0x498DD0,
        std::array<std::uint8_t, 16>{0x56, 0x53, 0x48, 0x81, 0xEC, 0xC8,
                                     0x00, 0x00, 0x00, 0x48, 0x8B, 0x05,
                                     0x68, 0x96, 0xC1, 0x00});
    const auto addFontFromFileTtfTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kAddFontFromFileTtfMethod, 0x499790,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                     0x81, 0xEC, 0x68, 0x01, 0x00, 0x00,
                                     0x0F, 0x29, 0xB4, 0x24});
    const auto getChineseGlyphRangesTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetChineseGlyphRangesMethod,
        0x4A2130,
        std::array<std::uint8_t, 16>{0x66, 0x83, 0x3D, 0xA8, 0x93, 0xC3,
                                     0x00, 0x00, 0x74, 0x08, 0x48, 0x8D,
                                     0x05, 0x9F, 0x93, 0xC3});
    const auto getImGuiIoTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetImGuiIoMethod, 0x4318A0,
        std::array<std::uint8_t, 16>{0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B,
                                     0x05, 0xC5, 0x51, 0xCB, 0x00, 0x48,
                                     0x85, 0xC0, 0x74, 0x09});
    const auto findGlyphNoFallbackTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kFindGlyphNoFallbackMethod,
        0x4A29B0,
        std::array<std::uint8_t, 16>{0x0F, 0xB7, 0xC2, 0x48, 0x63, 0x51,
                                     0x18, 0x48, 0x39, 0xD0, 0x73, 0x22,
                                     0x48, 0x8B, 0x51, 0x20});
    const auto hasTrinketTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioHasTrinketMethod,
        kMioHasTrinketRva,
        std::array<std::uint8_t, 16>{0x48, 0x83, 0xEC, 0x28, 0x83, 0xB9,
                                     0xA0, 0x29, 0x02, 0x00, 0x00, 0x74,
                                     0x17, 0x48, 0x81, 0xC1});
    const auto hasTrinketEquipedTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioHasTrinketEquipedMethod,
        kMioHasTrinketEquipedRva,
        std::array<std::uint8_t, 16>{0x48, 0x83, 0xEC, 0x28, 0x83, 0x7A,
                                     0x08, 0x08, 0x72, 0x49, 0x48, 0x8B,
                                     0x02, 0x48, 0xB9, 0x54});
    if (hasTrinketTarget == nullptr ||
        hasTrinketEquipedTarget == nullptr) {
        Runtime::Log("Self-Awareness HUD force is unavailable on this build; "
                     "the remaining hooks stay enabled.");
    }

    const auto revealExploredFogTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kRevealExploredFogMethod,
        kRevealExploredFogRva,
        std::array<std::uint8_t, 16>{0x56, 0x48, 0x83, 0xEC, 0x20, 0x48,
                                     0x89, 0xCE, 0xE8, 0x43, 0x42, 0x44,
                                     0x00, 0x81, 0xBE, 0x98});
    const auto mapUpdateGameplayTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMapUpdateGameplayMethod,
        kMapUpdateGameplayRva,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                     0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                     0x48, 0x81, 0xEC, 0x28});
    const std::uintptr_t mioLifeOffset = getVariableOffset("Mio", "life");
    const std::uintptr_t lifeShieldOffset =
        getVariableOffset("Mio::Life", "shield_points");
    const std::uintptr_t lifeExtraShieldOffset =
        getVariableOffset("Mio::Life", "additional_shields");
    if (mioLifeOffset == kMioLifeRva &&
        lifeShieldOffset == kLifeShieldPointsRva &&
        lifeExtraShieldOffset == kLifeAdditionalShieldsRva) {
        g_shieldPointsOffset =
            static_cast<std::size_t>(mioLifeOffset + lifeShieldOffset);
        g_additionalShieldsOffset =
            static_cast<std::size_t>(mioLifeOffset + lifeExtraShieldOffset);
    } else {
        Runtime::Log("Stable-point return keeps the vanilla single-layer cost on "
                     "this build.");
    }

    const auto openMenuTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kOpenMenuMethod, kOpenMenuRva,
        std::array<std::uint8_t, 16>{0x56, 0x57, 0x48, 0x83, 0xEC, 0x28,
                                     0x85, 0xD2, 0x74, 0x41, 0x89, 0xD6,
                                     0x48, 0x89, 0xCF, 0x89});

    const auto getFontSizeTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kGetFontSizeMethod, kGetFontSizeRva,
        std::array<std::uint8_t, 16>{0x48, 0x8B, 0x05, 0xB9, 0xD0, 0xC9, 0x00,
                                     0xF3, 0x0F, 0x10, 0x80, 0xA8, 0x1A, 0x00,
                                     0x00, 0xC3});
    if (getFontSizeTarget != nullptr) {
        g_getFontSize = reinterpret_cast<GetFontSizeFn>(getFontSizeTarget);
    }

    g_travelArrivalLoad = ResolveCodePatchBytes(
        game, imageSize, kTravelArrivalLoadRva, kTravelArrivalLoadOriginal,
        "fast-travel arrival guard");
    if (g_travelArrivalLoad == nullptr) {
        Runtime::Log("Fast-travel arrival fix is unavailable on this build; "
                     "travelling from outside a checkpoint may crash.");
    }
    g_trinketEditGate = ResolveCodePatchBytes(
        game, imageSize, kTrinketEditGateRva, kTrinketEditGateOriginal,
        "trinket edit gate");
    if (g_trinketEditGate == nullptr) {
        Runtime::Log("Edit-trinkets-anywhere is unavailable on this build; "
                     "the remaining hooks stay enabled.");
    }

    const auto equipTrinketTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kEquipTrinketMethod, kEquipTrinketRva,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41,
                                     0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83,
                                     0xEC, 0x68});
    const auto unequipTrinketTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUnequipTrinketMethod,
        kUnequipTrinketRva,
        std::array<std::uint8_t, 16>{0x56, 0x57, 0x48, 0x83, 0xEC, 0x58, 0x48,
                                     0x89, 0xD6, 0x48, 0x89, 0xCF, 0x48, 0x8B,
                                     0x05, 0x25});
    const auto hasTrinketSlowTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kMioHasTrinketSlowMethod,
        kMioHasTrinketSlowRva,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83,
                                     0xEC, 0x48, 0x48, 0x8B, 0x05, 0x48, 0x10,
                                     0x6D, 0x00});
    const auto travelPreSimTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kTravelPreSimUpdateMethod,
        kTravelPreSimUpdateRva,
        std::array<std::uint8_t, 16>{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41,
                                     0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81,
                                     0xEC, 0xF8});
    const auto updateFastTravelsTarget = ResolveAndValidate(
        getMethodOffset, game, imageSize, kUpdateFastTravelsMethod,
        kUpdateFastTravelsRva,
        std::array<std::uint8_t, 16>{0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81,
                                     0xEC, 0xF8, 0x00, 0x00, 0x00, 0x0F, 0x29,
                                     0xB4, 0x24});
    if (equipTrinketTarget != nullptr && unequipTrinketTarget != nullptr) {
        g_equipTrinket = reinterpret_cast<EquipTrinketFn>(equipTrinketTarget);
        g_unequipTrinket =
            reinterpret_cast<UnequipTrinketFn>(unequipTrinketTarget);
    } else {
        Runtime::Log("Loadout editor is unavailable on this build; the "
                     "remaining hooks stay enabled.");
    }

    if (revealExploredFogTarget == nullptr ||
        mapUpdateGameplayTarget == nullptr) {
        Runtime::Log("Map fog refresh is unavailable on this build; "
                     "the remaining hooks stay enabled.");
    } else {
        g_revealExploredFog =
            reinterpret_cast<RevealExploredFogFn>(revealExploredFogTarget);
    }

    if (trinketTarget == nullptr || locaTryTranslateTarget == nullptr ||
        locaTranslateTarget == nullptr || damageTarget == nullptr ||
        platformDamageTarget == nullptr || updateJumpTarget == nullptr ||
        updateChargeTarget == nullptr || updateHookTarget == nullptr ||
        updateSpiderTarget == nullptr || mioMovementTarget == nullptr ||
        simplePlatformDamageTarget == nullptr ||
        lootSpawnTarget == nullptr || spawnDeathCoinsFxTarget == nullptr ||
        pushCombatHitTarget == nullptr ||
        getFighterTarget == nullptr ||
        getRealDamageDealerTarget == nullptr ||
        isDescendantOfTarget == nullptr ||
        imGuiRenderTarget == nullptr || foregroundDrawListTarget == nullptr ||
        mainViewportTarget == nullptr || addRectFilledTarget == nullptr ||
        addTextTarget == nullptr || addTextWithFontTarget == nullptr ||
        imFontAtlasBuildTarget == nullptr ||
        addFontFromFileTtfTarget == nullptr ||
        getChineseGlyphRangesTarget == nullptr ||
        getImGuiIoTarget == nullptr ||
        findGlyphNoFallbackTarget == nullptr) {
        Runtime::SetHookError(
            L"Game functions do not match this Mod; hooks are disabled.");
        return false;
    }

    g_getForegroundDrawList = reinterpret_cast<GetForegroundDrawListFn>(
        foregroundDrawListTarget);
    g_getFighter = reinterpret_cast<GetFighterFn>(getFighterTarget);
    g_getRealDamageDealer = reinterpret_cast<GetRealDamageDealerFn>(
        getRealDamageDealerTarget);
    g_isDescendantOf =
        reinterpret_cast<IsDescendantOfFn>(isDescendantOfTarget);
    g_getMainViewport =
        reinterpret_cast<GetMainViewportFn>(mainViewportTarget);
    g_addRectFilled = reinterpret_cast<AddRectFilledFn>(addRectFilledTarget);
    g_addText = reinterpret_cast<AddTextFn>(addTextTarget);
    g_addTextWithFont =
        reinterpret_cast<AddTextWithFontFn>(addTextWithFontTarget);
    g_addFontFromFileTtf =
        reinterpret_cast<AddFontFromFileTtfFn>(addFontFromFileTtfTarget);
    g_getChineseGlyphRanges = reinterpret_cast<GetChineseGlyphRangesFn>(
        getChineseGlyphRangesTarget);
    g_getImGuiIo = reinterpret_cast<GetImGuiIoFn>(getImGuiIoTarget);
    g_findGlyphNoFallback = reinterpret_cast<FindGlyphNoFallbackFn>(
        findGlyphNoFallbackTarget);
    g_mioTakePlatformDamageSimple =
        reinterpret_cast<MioTakePlatformDamageSimpleFn>(
            simplePlatformDamageTarget);

    const std::uintptr_t mioJumpOffset =
        getVariableOffset("Mio", "jump");
    const std::uintptr_t jumpRemainingOffset =
        getVariableOffset("Mio::Jump", "remaining");
    const std::uintptr_t mioLocoOffset =
        getVariableOffset("Mio", "loco");
    const std::uintptr_t fallingOffset =
        getVariableOffset("Mio::Loco", "falling");
    const std::uintptr_t groundFlagsOffset =
        getVariableOffset("Mio::Loco", "ground_flags");
    const std::uintptr_t locoIceOffset =
        getVariableOffset("Mio::Loco", "ice");
    const std::uintptr_t iceOnIceOffset =
        getVariableOffset("Mio::Loco::Ice", "on_ice");
    const std::uintptr_t iceAirControlLossOffset =
        getVariableOffset("Mio::Loco::Ice", "air_control_loss");
    const std::uintptr_t locoFanOffset =
        getVariableOffset("Mio::Loco", "fan");
    const std::uintptr_t fanActiveOffset =
        getVariableOffset("Mio::Loco::Fan", "active");
    const std::uintptr_t fanFrictionOffset =
        getVariableOffset("Mio::Loco::Fan", "friction");
    const std::uintptr_t trackedValueOffset =
        getVariableOffset("Tracked<bool>", "_value");
    const std::uintptr_t mioChargeOffset =
        getVariableOffset("Mio", "charge");
    const std::uintptr_t chargeValueOffset =
        getVariableOffset("Mio::Charge", "charge");
    const std::uintptr_t chargeWasStolenOffset =
        getVariableOffset("Mio::Charge", "was_stolen");
    const std::uintptr_t chargeStealThisFrameOffset =
        getVariableOffset("Mio::Charge", "steal_this_frame");
    const std::uintptr_t gameRva =
        getStaticVariableOffset("game");
    const std::uintptr_t gameMioOffset =
        getVariableOffset("Game", "mio");
    const std::uintptr_t gameCombatOffset =
        getVariableOffset("Game", "combat");
    const std::uintptr_t mioNodeOffset =
        getVariableOffset("Mio", "node");
    const std::uintptr_t combatHitsOffset =
        getVariableOffset("Combat_system", "hits");
    const std::uintptr_t fighterRootOffset =
        getVariableOffset("Fighter", "root");
    const std::uintptr_t fighterNodeOffset =
        getVariableOffset("Fighter", "node");
    const std::uintptr_t combatHitVictimOffset =
        getVariableOffset("Combat_hit", "victim_node");
    const std::uintptr_t combatHitDamageOffset =
        getVariableOffset("Combat_hit", "damage");
    const std::uintptr_t damageModifierOffset =
        getVariableOffset("Damage", "modifier");
    const std::uintptr_t viewportWorkPositionOffset =
        getVariableOffset("ImGuiViewport", "WorkPos");
    const std::uintptr_t viewportWorkSizeOffset =
        getVariableOffset("ImGuiViewport", "WorkSize");
    if (mioJumpOffset != 0xB9C || jumpRemainingOffset != 0x00 ||
        mioLocoOffset != 0x8B8 || fallingOffset != 0x10 ||
        groundFlagsOffset != 0x3C ||
        locoIceOffset != 0x104 || iceOnIceOffset != 0x00 ||
        iceAirControlLossOffset != 0x04 ||
        locoFanOffset != 0x10C || fanActiveOffset != 0x00 ||
        fanFrictionOffset != 0x14 ||
        trackedValueOffset != 0x08 || mioChargeOffset != 0x21D58 ||
        chargeValueOffset != 0x00 || chargeWasStolenOffset != 0x08 ||
        chargeStealThisFrameOffset != 0x09 ||
        gameRva != 0x10EFBF0 || gameMioOffset != 0x60 ||
        gameCombatOffset != 0x24EA0 || mioNodeOffset != 0x2F8 ||
        combatHitsOffset != 0x38 || fighterRootOffset != 0x08 ||
        fighterNodeOffset != 0x10 || combatHitVictimOffset != 0x08 ||
        combatHitDamageOffset != 0x38 || damageModifierOffset != 0x08 ||
        viewportWorkPositionOffset != 0x18 ||
        viewportWorkSizeOffset != 0x20) {
        Runtime::SetHookError(
            L"Player structure layout mismatch; hooks are disabled.");
        Runtime::Log("Player structure layout mismatch.");
        return false;
    }
    g_jumpRemainingOffset = mioJumpOffset + jumpRemainingOffset;
    g_fallingValueOffset =
        mioLocoOffset + fallingOffset + trackedValueOffset;
    g_groundFlagsOffset = mioLocoOffset + groundFlagsOffset;
    g_iceStateOffset = mioLocoOffset + locoIceOffset;
    g_fanStateOffset = mioLocoOffset + locoFanOffset;
    g_chargeValueOffset = mioChargeOffset + chargeValueOffset;
    g_chargeWasStolenOffset = mioChargeOffset + chargeWasStolenOffset;
    g_chargeStealThisFrameOffset =
        mioChargeOffset + chargeStealThisFrameOffset;
    auto* gameBytes = reinterpret_cast<std::uint8_t*>(game) + gameRva;
    g_mio = gameBytes + gameMioOffset;
    g_combatSystem = gameBytes + gameCombatOffset;
    g_game = gameBytes;
    g_combatHits = reinterpret_cast<CombatHitArray*>(
        gameBytes + gameCombatOffset + combatHitsOffset);
    g_mioNodeOffset = mioNodeOffset;

    MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) {
        Runtime::SetHookError(
            L"MinHook initialization failed; hooks are disabled.");
        Runtime::Log(std::string("MH_Initialize failed: ") +
                     MH_StatusToString(status));
        return false;
    }

    std::vector<void*> created;
    const bool createdAll =
        CreateHook(trinketTarget, reinterpret_cast<void*>(HookTrinketSlotCost),
                   reinterpret_cast<void**>(&g_originalTrinketSlotCost),
                   created) &&
        CreateHook(locaTryTranslateTarget,
                   reinterpret_cast<void*>(HookLocaTryTranslate),
                   reinterpret_cast<void**>(&g_originalLocaTryTranslate),
                   created) &&
        CreateHook(locaTranslateTarget,
                   reinterpret_cast<void*>(HookLocaTranslate),
                   reinterpret_cast<void**>(&g_originalLocaTranslate),
                   created) &&
        CreateHook(damageTarget, reinterpret_cast<void*>(HookMioTakeDamage),
                   reinterpret_cast<void**>(&g_originalMioTakeDamage),
                   created) &&
        CreateHook(platformDamageTarget,
                   reinterpret_cast<void*>(HookMioTakePlatformDamage),
                   reinterpret_cast<void**>(&g_originalMioTakePlatformDamage),
                   created) &&
        CreateHook(updateJumpTarget, reinterpret_cast<void*>(HookUpdateJump),
                   reinterpret_cast<void**>(&g_originalUpdateJump), created) &&
        CreateHook(updateChargeTarget,
                   reinterpret_cast<void*>(HookUpdateCharge),
                   reinterpret_cast<void**>(&g_originalUpdateCharge),
                   created) &&
        CreateHook(updateHookTarget, reinterpret_cast<void*>(HookUpdateHook),
                   reinterpret_cast<void**>(&g_originalUpdateHook), created) &&
        CreateHook(updateSpiderTarget,
                   reinterpret_cast<void*>(HookUpdateSpider),
                   reinterpret_cast<void**>(&g_originalUpdateSpider),
                   created) &&
        CreateHook(mioMovementTarget,
                   reinterpret_cast<void*>(HookMioMovement),
                   reinterpret_cast<void**>(&g_originalMioMovement),
                   created) &&
        CreateHook(lootSpawnTarget, reinterpret_cast<void*>(HookLootSpawn),
                   reinterpret_cast<void**>(&g_originalLootSpawn), created) &&
        CreateHook(spawnDeathCoinsFxTarget,
                   reinterpret_cast<void*>(HookSpawnDeathCoinsFx),
                   reinterpret_cast<void**>(&g_originalSpawnDeathCoinsFx),
                   created) &&
        CreateHook(pushCombatHitTarget,
                   reinterpret_cast<void*>(HookPushCombatHit),
                   reinterpret_cast<void**>(&g_originalPushCombatHit),
                   created) &&
        CreateHook(imFontAtlasBuildTarget,
                   reinterpret_cast<void*>(HookImFontAtlasBuild),
                   reinterpret_cast<void**>(&g_originalImFontAtlasBuild),
                   created) &&
        CreateHook(imGuiRenderTarget,
                   reinterpret_cast<void*>(HookImGuiRender),
                   reinterpret_cast<void**>(&g_originalImGuiRender), created);

    if (!createdAll) {
        RemoveHooks(created);
        Runtime::SetHookError(L"Hook creation failed; hooks are disabled.");
        return false;
    }

    if (hasTrinketTarget != nullptr &&
        !CreateHook(hasTrinketTarget,
                    reinterpret_cast<void*>(HookMioHasTrinket),
                    reinterpret_cast<void**>(&g_originalMioHasTrinket),
                    created)) {
        Runtime::Log("Self-Awareness HUD (active set) hook could not be "
                     "created; the remaining hooks stay enabled.");
    }
    if (hasTrinketSlowTarget != nullptr &&
        !CreateHook(hasTrinketSlowTarget,
                    reinterpret_cast<void*>(HookMioHasTrinketSlow),
                    reinterpret_cast<void**>(&g_originalMioHasTrinketSlow),
                    created)) {
        Runtime::Log("Trinket slow-query hook could not be created; the "
                     "remaining hooks stay enabled.");
    }
    if (hasTrinketEquipedTarget != nullptr &&
        !CreateHook(hasTrinketEquipedTarget,
                    reinterpret_cast<void*>(HookMioHasTrinketEquiped),
                    reinterpret_cast<void**>(&g_originalMioHasTrinketEquiped),
                    created)) {
        Runtime::Log("Self-Awareness HUD (equipped) hook could not be "
                     "created; the remaining hooks stay enabled.");
    }
    if (openMenuTarget != nullptr &&
        !CreateHook(openMenuTarget, reinterpret_cast<void*>(HookOpenMenu),
                    reinterpret_cast<void**>(&g_originalOpenMenu), created)) {
        Runtime::Log("Menu probe hook could not be created; the remaining hooks "
                     "stay enabled.");
    }
    if (g_revealExploredFog != nullptr && mapUpdateGameplayTarget != nullptr &&
        !CreateHook(mapUpdateGameplayTarget,
                    reinterpret_cast<void*>(HookMapUpdateGameplay),
                    reinterpret_cast<void**>(&g_originalMapUpdateGameplay),
                    created)) {
        g_revealExploredFog = nullptr;
        Runtime::Log("Map fog refresh hook could not be created; "
                     "the remaining hooks stay enabled.");
    }
    if (updateFastTravelsTarget != nullptr &&
        !CreateHook(updateFastTravelsTarget,
                    reinterpret_cast<void*>(HookUpdateFastTravels),
                    reinterpret_cast<void**>(&g_originalUpdateFastTravels),
                    created)) {
        Runtime::Log("Fast-travel arrival hook could not be created; staying "
                     "on the code-cave guard only.");
    }
    {
        char line[128]{};
        std::snprintf(line, sizeof(line),
                      "travel: arrival hook installed=%d (target=%p)",
                      updateFastTravelsTarget != nullptr ? 1 : 0,
                      updateFastTravelsTarget);
        Runtime::AppendDiagnostic(line);
    }
    if (travelPreSimTarget != nullptr &&
        !CreateHook(travelPreSimTarget,
                    reinterpret_cast<void*>(HookTravelPreSimUpdate),
                    reinterpret_cast<void**>(&g_originalTravelPreSimUpdate),
                    created)) {
        Runtime::Log("Travel pre_sim_update probe hook could not be created; "
                     "the remaining hooks stay enabled.");
    }

    status = EnableHooks(created);
    if (status != MH_OK) {
        RemoveHooks(created);
        Runtime::SetHookError(L"Hook activation failed; hooks are disabled.");
        Runtime::Log(std::string("MH_EnableHook failed: ") +
                     MH_StatusToString(status));
        return false;
    }

    if (!UpdateEnvironmentCodePatches()) {
        Runtime::SetHookError(
            L"Environment code patches could not be applied.");
        Runtime::Log("Environment code patch activation failed.");
        return false;
    }

    if (!UpdateTrinketEditPatches()) {
        Runtime::Log("Edit-trinkets-anywhere patch could not be applied.");
    }

    if (!UpdateTravelArrivalPatch()) {
        Runtime::Log("Fast-travel arrival fix could not be applied.");
    }

    Runtime::SetCrashStateWriter(&WriteCrashState);
    Runtime::hooksReady.store(true, std::memory_order_release);
    Runtime::SetHookError(L"");
    Runtime::Log("Hooks installed: trinket cost, no-hit, zero damage, "
                  "infinite double jump, zero energy cost for hook/glide/wall, "
                  "outgoing damage, early wind/ice immunity, money multiplier, "
                  "stable-point return, 42 localized charm descriptions, "
                  "Self-Awareness HUD (active set + equipped), Chinese font "
                  "atlas, and UI.");
    return true;
}

} // namespace MioQol::GameHooks
