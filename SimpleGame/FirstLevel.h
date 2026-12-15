#pragma once

#include "MonsterGrowth.h"
#include "LevelMap.h"
#include "WorldPlayer.h"
#include "WorldSet.h"
#include "Actor.h"
#include "RpgProgress.h"
#include "OpenWorldState.h"
#include "SaveSlots.h"
#include "OpeningVideo.h"
#include <chrono>
#include <random>
#include <utility>

namespace tutorial
{
    struct ManifestJson;

    class FirstLevel
    {
    public:
        void Reset();
        void PlayOpening();
        void SaveOnExit();

        bool WantsExit() const
        {
            return exitRequested;
        }

        // True once the player is in the main game (after new game or continue).
        bool InSession() const
        {
            return sessionActive;
        }

        void SetWorldSeed(std::uint32_t seed)
        {
            fixedWorldSeed = seed;
            hasFixedWorldSeed = true;
        }

        void InitializeRendering(bool legacy, TutorialRenderer& renderer);
        void ShutdownRendering();
        void Update(float dt);
        void UpdateAudioMusic(float dt, bool immediate = false);
        void Draw(TutorialRenderer& renderer);
        void KeyDown(unsigned char key);
        void KeyUp(unsigned char key);
        void ClearInput();
        void Attack();
        void PointerMove(Vec2 position);
        void PointerLeave();
        void PointerDown(Vec2 position);
        void PointerUp();
        std::string MonitoringSnapshot(bool focused) const;

        void ShowNotice(const std::wstring& message)
        {
            Notify(message);
        }

        void VisitActors(const ActorVisitor& visitor);
        Actor* FindActor(ActorId id);

    private:
        struct Enemy : Actor
        {
            Enemy() : Actor(ActorKind::Enemy, {}, L"사냥터 몬스터")
            {
            }

            Vec2 home;
            Vec2 firstSpawn;
            bool hasSpawned = false;
            Vec2 aim;
            int kind = 0;
            int level = 1;
            int health = 40;
            int maxHealth = 40;
            float windup = 0;
            float cooldown = 0;
            float respawn = 0;
            HitReaction reaction;
            float deathElapsed = -1;
            float poseTime = 0;
            float speed = 1.5f, size = 1;

            // Boss only (FirstLevelBoss.cpp).
            BossAttack attack = BossAttack::Bite;
            float windupTotal = EnemyWindupSeconds;
            float charge = 0; // seconds of the rush left
            Vec2 chargeDirection;
            bool chargeHit = false;
            int summons = 0;
            float heal = 0;
        };

        struct Loot : Actor
        {
            Loot(Vec2 position, ItemKind kind, int value, float lifetime = 180)
                : Actor(ActorKind::Loot, position, L"전리품"), kind(kind), value(value)
            {
                SetLifetime(lifetime);
                if (kind == ItemKind::Weapon || kind == ItemKind::Armor)
                {
                    equipment = value >= LegendValue
                                    ? EquipmentItem::Legend(kind, value - LegendValue)
                                    : EquipmentItem::Create(kind, value, static_cast<unsigned>(GetId()));
                }
            }

            // Equipment loot carries its tier, or this number plus the boss for a legendary piece.
            static constexpr int LegendValue = 100;

            static int EquipmentValue(const EquipmentItem& item)
            {
                return item.Legendary() ? LegendValue + item.variant : item.tier;
            }

            ItemKind kind;
            int value;
            EquipmentItem equipment;
        };

        struct Effect : Actor
        {
            Effect(Vec2 position, std::wstring label, unsigned color, float life, float height = 83)
                : Actor(ActorKind::Effect, position, std::move(label)), color(color), anchorHeight(height)
            {
                SetLifetime(life);
            }

            unsigned color;
            float anchorHeight;
        };

        struct HitFxSheet
        {
            std::string file;
            Vec2 frameSize;
            Vec2 sizeMetres{1, 1};
            int frames = 0;
            float fps = 0;
            bool loop = false;
            bool additive = false;
            bool billboard = true;
        };

        struct HitFx : Actor
        {
            HitFx(const char* key, Vec2 position, float height, Vec2 direction, float lifetime, unsigned tint)
                : Actor(ActorKind::Effect, position, L"전투 효과"), key(key), height(height),
                  direction(direction), duration(lifetime), tint(tint)
            {
                SetLifetime(lifetime);
            }

            const char* key;
            float height;
            Vec2 direction;
            float duration;
            unsigned tint;
        };

        void InitializeHitFx(TutorialRenderer& renderer);
        void UpdateHitFx(float dt);
        void AddHitFx(const char* key,
                      Vec2 position,
                      float height = 0,
                      Vec2 direction = {1, 0},
                      unsigned tint = 0xffffff);
        void AddImpact(Vec2 position, float height, const char* burst);
        void AddEnemyImpact(const Enemy& enemy);
        void PlayerTookHit(Vec2 from);
        void PlayerLandedHit(HitReaction& target, bool finalBlow, float weight = 1);
        void ShakeCamera(float pixels, float seconds);
        void UpdateShakeOffset(Vec2 canvasPerPixel);
        Vec2 ViewCamera() const;
        const char* EnemyBurst(int kind) const;
        void DrawHitFx(TutorialRenderer& renderer);
        void DrawHurtVignette(TutorialRenderer& renderer);
        bool DrawHitFxSheet(TutorialRenderer& renderer,
                            const char* key,
                            Vec2 position,
                            float height,
                            Vec2 direction,
                            float elapsed,
                            Color tint);
        std::map<std::string, HitFxSheet> hitFxSheets;
        std::vector<HitFx> hitFx;
        std::string hurtVignette;
        float hurtVignetteTime = 0;
        bool slashPending = false;
        HitReaction playerReaction;
        bool playerHitPending = false;
        float swingStop = 0;
        float shakeTime = 0, shakeDuration = 0, shakePixels = 0;
        Vec2 shakeOffset;

        enum class DamageKind
        {
            Normal,
            Critical,
            Player,
            Heal,
            Dodge
        };

        struct DamageGlyph
        {
            Vec2 origin, size;
            float advance;
        };

        struct DamageFont
        {
            std::string file;
            std::map<char, DamageGlyph> glyphs;
        };

        struct DamageWord
        {
            std::string file;
            Vec2 size;
        };

        struct DamageNumber : Actor
        {
            DamageNumber(const Actor& actor, DamageKind kind, int amount, float height, size_t lane);
            ActorId target;
            DamageKind kind;
            std::string digits;
            float height;
            size_t lane;
        };

        void InitializeDamageNumbers(TutorialRenderer& renderer, const ManifestJson& manifest);
        void AddDamageNumber(const Actor& actor, DamageKind kind, int amount, float height);
        void DrawDamageNumbers(TutorialRenderer& renderer);
        void UpdateDamageNumbers(float dt);
        std::array<DamageFont, 4> damageFonts;
        DamageWord criticalWord, dodgeWord;
        std::vector<DamageNumber> damageNumbers;
        float dodgeProtection = 0;

        enum class Screen
        {
            Intro,
            Play,
            Pause,
            Settings,
            SaveSlots,
            Confirm,
            Guide,
            Stats,
            Inventory
        };

        enum class UIAction
        {
            Attack,
            Dodge,
            Pickup,
            Potion,
            Stats,
            Inventory,
            Rest,
            Strength,
            Vitality,
            Agility,
            CloseStats
        };

        struct ActionButton : Actor
        {
            ActionButton(UIAction action, Vec2 position, float size, const wchar_t* title, const wchar_t* key)
                : Actor(ActorKind::Overlay, position, title, ActorSpace::Screen), action(action), size(size),
                  key(key)
            {
            }

            UIAction action;
            float size;
            std::wstring key;

            bool Contains(Vec2 point) const
            {
                Vec2 p = GetPosition();
                return IsVisible() && IsActive() && point.x >= p.x && point.x < p.x + size &&
                       point.y >= p.y && point.y < p.y + size;
            }
        };

        std::vector<ActionButton> actionButtons;
        std::vector<ActionButton> statButtons;
        // Inventory hit targets share the same screen Actor and logical coordinates as rendering.
        std::vector<ActionButton> inventoryButtons;
        std::map<std::string, std::array<float, 4>> inventoryLayout;
        int pressedInventory = -1;
        Vec2 inventoryPress;
        bool inventoryDragging = false;
        void InitializeInventory();
        void DrawInventory(TutorialRenderer& renderer);
        void DrawEquipmentIcon(TutorialRenderer& renderer, const EquipmentItem& item, float size);
        void FinishInventoryClick(int source);
        int pressedStat = -1;
        Actor statusFrame{ActorKind::Overlay, {0, -537}, L"플레이어 상태", ActorSpace::Screen};
        Actor actionBar{ActorKind::Overlay, {}, L"행동 단축바", ActorSpace::Screen};
        Vec2 pointer{-1, -1};
        int pressedAction = -1;
        bool pointerValid = false;
        void InitializeActions();
        void ActivateAction(UIAction action);
        bool ActionEnabled(UIAction action) const;
        void Dodge();
        void DebugTeleportToVillage(int index);
        void DebugTeleportToRegion(int index);
        void DebugTeleport(Vec2 centre,
                           int range,
                           int village,
                           int region,
                           unsigned char key,
                           const std::wstring& name,
                           const std::string& id);
        void DrawActionBar(TutorialRenderer& renderer);
        void DrawStats(TutorialRenderer& renderer);
        void DrawActionIcon(TutorialRenderer& renderer, UIAction action, float size);

        bool legacyRendering = false;
        WorldPlayer player3D;
        WorldSet worldSet;
        void BuildWorldVisuals();
        void UpdateWorldVisuals(float dt);
        float deathTime = -1;
        LevelMap map;
        RpgProgress progress;
        OpenWorldState world;
        std::vector<Resident> residents;
        std::vector<Actor> villageBuildings;
        Actor herbSite{ActorKind::Prop, {28.5f, 18.5f}, L"약초 길 · 오래된 표식"};
        Actor relicSite{ActorKind::Prop, {44.5f, 18.5f}, L"세라프 잔해 관측 지점"};
        std::string talkingTo;
        std::wstring conversation;
        float herbRegrow = 0;

        void InitializeWorld();
        void UpdateWorld(float dt);
        void UpdateResidentMotion(float dt);
        void ResolveNpcSpacing();
        float EnemyEffectHeight(int kind) const;
        void PlanRoute(Resident& npc, Vec2 destination);
        void InitializeExpandedVillages();
        void UpdateVillageNetwork(float dt);
        void SyncStoryVillage(bool fromStory);
        Resident* VillageBuyer(int village);
        int routeBudget = 4;
        bool WorldInteract();
        void WorldChoice(int choice);
        void AttackResident();
        void StartResidentAttack(Resident& npc, Actor& target);
        bool IsChildActor(ActorId id) const;
        void UpdateResidentAttacks(float dt);
        void ResolveResidentAttack(Resident& npc);
        void ResolvePlayerAttack();
        void PlayWorldSound(const char* event, Vec2 position) const;
        void PlayFootstep() const;
        bool InspectBuildingEntrance();
        void DropInventoryItem();
        int uiHover = -1;
        int settingsPressed = -1;
        int settingsRow = 0;
        void ToggleAudioMute();
        void OpenSettings();
        void SettingsKey(unsigned char key);
        int SettingsControlAt(Vec2 position) const;
        void ApplySettingsControl(int row, int direction);
        void DrawSettings(TutorialRenderer& renderer);
        void DrawSaveIndicator(TutorialRenderer& renderer);

        bool Paused() const
        {
            return screen == Screen::Pause || screen == Screen::Settings || screen == Screen::SaveSlots ||
                   screen == Screen::Confirm;
        }

        enum class MenuCommand
        {
            Continue,
            NewGame,
            LoadList,
            Settings,
            Quit,
            Resume,
            SaveList,
            Title,
            Slot,
            Back,
            Confirm,
            Cancel,
            Enter,
            LoadSlot,
            WriteSlot,
            DeleteSlot
        };

        struct MenuEntry
        {
            MenuCommand command;
            const wchar_t* label;
            bool enabled = true;
        };

        struct TitleMote
        {
            Vec2 position;
            float size = 12, speed = 15, sway = 0, age = 0, life = 4;
        };

        // Menu rows at or above this value are the delete buttons of save cards; MenuCloseRow is the close box.
        static constexpr int MenuDeleteRow = 10, MenuCloseRow = 20;
        std::array<SaveSlotInfo, SaveSlots.size()> slotInfo{};
        bool exitRequested = false;
        bool writingSlot = false;
        int menuRow = 0, menuPressed = -1;
        std::wstring menuFeedback;
        Screen settingsReturn = Screen::Pause;
        Screen confirmationParent = Screen::Intro;
        int confirmationParentRow = 0;
        MenuCommand confirmationCommand = MenuCommand::NewGame;
        SaveSlot confirmationSlot = SaveSlot::Auto;
        std::wstring confirmationMessage;
        float menuClock = 0, titleSince = 0, titleShift = 0;
        OpeningVideo opening;
        std::vector<TitleMote> titleMotes;
        std::mt19937 titleRandom{27};

        bool HasSaveMenu() const;
        Screen SessionMenu() const;
        int MenuRowCount() const;
        MenuEntry MenuEntryAt(int row) const;
        int MenuRowAt(Vec2 position) const;
        int SlotIndexAt(int row) const;
        void MenuKey(unsigned char key);
        void MoveMenuRow(int step);
        void ActivateMenuRow(int row);
        void MenuError(const wchar_t* message);
        void RefreshSaveSlots();
        std::optional<SaveSlot> NewestSaveSlot() const;
        bool AllowMenuSave();
        void StartNewGame();
        void OpenSaveSlots(bool writing);
        void ChooseSaveSlot(SaveSlot slot);
        void LoadMenuSlot(SaveSlot slot);
        void WriteMenuSlot(SaveSlot slot);
        void ConfirmMenu(MenuCommand command, std::wstring message, SaveSlot slot = SaveSlot::Auto);
        void FinishConfirmation(bool accepted);
        void UpdateTitle(float dt);
        void DrawTitle(TutorialRenderer& renderer);
        void DrawMenuButton(TutorialRenderer& renderer,
                            float x,
                            float y,
                            float w,
                            float h,
                            const wchar_t* label,
                            bool enabled,
                            bool selected,
                            bool pressed);
        void DrawSaveMenu(TutorialRenderer& renderer);
        void DrawMenuScreen(TutorialRenderer& renderer, Screen which);
        void DrawSaveCards(TutorialRenderer& renderer);
        void DrawConfirmation(TutorialRenderer& renderer);
        void DrawNewGameGuide(TutorialRenderer& renderer);

        int musicVillage = -1, musicRoadX = -1, musicRoadY = -1;
        bool musicNearRoad = true;
        float recentCombat = 0, combatMusicHold = 0;
        float loadGrace = 0;

        struct Threats
        {
            bool targeted = false;
            bool danger = false;
        };

        Threats PlayerThreats() const;
        bool InCombat() const;
        void WorldInterface(TutorialRenderer& renderer);

        enum class QuestState
        {
            Active,
            TurnIn,
            Done,
            Failed
        };

        struct QuestLine
        {
            const wchar_t* title;
            std::wstring objective;
            QuestState state;
        };

        // In-game cutscene played when entering the world: kind 1 new game, 11 continue, 0 none.
        struct Cutscene
        {
            int kind = 0;
            float t = 0, duration = 0;
            Vec2 cameraFrom, walkFrom, walkTo, lookFacing{1, 0};
            std::wstring title, subtitle;
        } cutscene;

        void StartCutscene(bool newGame);
        Vec2 CutsceneStep(float dt, float& walkScale);
        Vec2 CutsceneCamera() const;
        void EndCutscene();
        void DrawCutscene(TutorialRenderer& renderer);

        int pressedChoice = -1;
        std::vector<QuestLine> QuestLines() const;
        std::wstring GrowthObjective() const;
        int QuestMarker(const Resident& npc) const;
        const std::string& EventStage(const char* id) const;
        std::array<std::wstring, 4> DialogueChoices(const Resident& npc, std::array<bool, 4>& enabled) const;
        int DialogueChoiceAt(Vec2 position) const;
        void DrawWorldStatus(TutorialRenderer& renderer);
        void DrawQuestTracker(TutorialRenderer& renderer);
        void DrawJournal(TutorialRenderer& renderer);
        void DrawDialogue(TutorialRenderer& renderer, const Resident& npc);
        void DrawQuestMarker(TutorialRenderer& renderer, const Resident& npc, float height);
        void DrawWorldActor(TutorialRenderer& renderer, int kind, int index, Vec2 position);
        void RecordWorld(const std::string& id,
                         const std::wstring& message,
                         int origin = 0,
                         Resident* witness = nullptr);
        void PublishVillageNews(const std::string& kind,
                                const std::wstring& title,
                                int origin,
                                Resident* witness = nullptr);
        Resident* ResidentById(const std::string& id);
        std::mt19937 random;
        float legendHealing = 0; // part of a health point gathered by the slime king's armour
        std::uint32_t fixedWorldSeed = 0;
        bool hasFixedWorldSeed = false;
        std::vector<Enemy> enemies;
        std::vector<Loot> loot;
        std::vector<Effect> effects;
        std::vector<int> flow;

        struct Scenery : Actor
        {
            Scenery(Vec2 position, Ground tile)
                : Actor(ActorKind::Prop, position, tile == Ground::Tree ? L"나무" : L"바위"), tile(tile)
            {
            }

            Ground tile;
        };

        std::vector<Scenery> scenery;
        static constexpr int SceneryCell = 16,
                             SceneryColumns = (LevelMap::Width + SceneryCell - 1) / SceneryCell,
                             SceneryRows = (LevelMap::Height + SceneryCell - 1) / SceneryCell;
        std::vector<std::vector<int>> sceneryCells; // scenery indices per 16x16-tile cell
        Actor player{ActorKind::Player, {}, L"모험가"};
        Actor shelter{ActorKind::Prop, {6.5f, 14.5f}, L"야영지 천막"};
        Actor campfire{ActorKind::Prop, {10.5f, 18.5f}, L"야영지 모닥불"};
        Actor keeper{ActorKind::NPC, {7.5f, 16.5f}, L"야영지 관리인"};
        Actor background{ActorKind::Overlay, {}, L"배경", ActorSpace::Screen};
        Actor hud{ActorKind::Overlay, {}, L"사냥터 HUD", ActorSpace::Screen};
        Vec2 camera;
        Vec2 facing{1, 0};
        Vec2 dashDirection{1, 0};
        bool keys[256] = {};
        bool moving = false;
        bool allocatedPoint = false;
        Screen screen = Screen::Intro;
        int health = 100;
        float time = 0;
        float attackCooldown = 0;
        AttackAnimation playerAttack;
        float dash = 0;
        float dashCooldown = 0;
        float invulnerable = 0;
        float flowTimer = 0;
        float noticeTimer = 0;
        std::wstring notice;

        enum class SaveBlock
        {
            None,
            Combat,
            NoLivingPlayer
        };

        bool sessionActive = false;
        bool autoSavePending = false;
        int autoSaveVillage = -1, autoSaveSegment = -1;
        float saveIndicator = 0;
        std::chrono::steady_clock::time_point nextAutoSaveAttempt =
            (std::chrono::steady_clock::time_point::min)();
        void UpdateAutoSave();
        bool TryAutoSave(bool endingSession);
        SaveBlock SaveBlocked() const;
        void ResetSession(std::optional<std::uint32_t> seed = std::nullopt);
        SaveGame CaptureSave() const;
        bool SaveCurrentGame(SaveSlot slot);
        bool LoadGame(SaveSlot slot);
        void RestoreSave(SaveGame save);
        Vec2 SafeLoadPosition(Vec2 position, const std::string& region) const;
        void GenerateMap(std::uint32_t seed);
        void CreateActors();
        void WorldLabels(TutorialRenderer& renderer);
        void Respawn(Enemy& enemy);

        // Monster growth and the field boss (FirstLevelBoss.cpp).
        Enemy* Boss();
        const Enemy* Boss() const;
        void SetEnemyStrength(Enemy& enemy) const;
        void UpdateMonsterGrowth();
        void AddBoss(int kind, Vec2 position);
        void RemoveBoss();
        bool StartBoss(bool nearby);
        void EndBoss(const char* result);
        void UpdateBoss();
        void BossDefeated(const Enemy& enemy);
        void StrikeEnemy(Enemy& enemy, int damage, bool critical);
        void UpdateLegendArmor(float dt);
        void DebugNextEquipment();
        void BossSummon(Enemy& boss);
        void BossHitPlayer(const Enemy& boss, BossAttack attack);
        void UpdateBossAttack(Enemy& boss, float dt);
        void ChasePlayer(Enemy& enemy, float speed, float dt);
        void DrawEnemyWarning(TutorialRenderer& renderer, const Enemy& enemy) const;
        void DrawBossBar(TutorialRenderer& renderer);
        void Defeat(Enemy& enemy);
        void UpdateEnemies(float dt);
        void Interact();
        void UsePotion();
        void Notify(const std::wstring& message);
        void ChangeScreen(Screen next);
        bool ClearLine(Vec2 from, Vec2 to) const;
        Vec2 Project(Vec2 position, float elevation = 0) const;
        void Terrain(TutorialRenderer& renderer);
        void Actors(TutorialRenderer& renderer);
        void Interface(TutorialRenderer& renderer);
        void PlayerStatusFrame(TutorialRenderer& renderer);
        void DrawMinimap(TutorialRenderer& renderer);

        // Map textures and the explored ("revealed") mask, in 4 x 4 tile cells.
        static constexpr int ExploreCell = 4,
                             ExploreColumns = (LevelMap::Width + ExploreCell - 1) / ExploreCell,
                             ExploreRows = (LevelMap::Height + ExploreCell - 1) / ExploreCell;

        struct MapView
        {
            float x, y, w, h; // screen rectangle
            Vec2 origin;      // world tile at the rectangle's top-left
            float scale;      // screen pixels per tile

            Vec2 Screen(Vec2 world) const
            {
                return {x + (world.x - origin.x) * scale, y + (world.y - origin.y) * scale};
            }

            bool Inside(Vec2 p, float margin = 0) const
            {
                return p.x >= x - margin && p.y >= y - margin && p.x <= x + w + margin &&
                       p.y <= y + h + margin;
            }
        };

        std::vector<unsigned char> explored = std::vector<unsigned char>(ExploreColumns * ExploreRows, 0);
        bool mapOpen = false, exploredDirty = true, mapTextureDirty = true;
        unsigned mapTexture = 0, fogTexture = 0;
        void MarkExplored();
        void EnsureMapTextures();
        void DrawMapLayer(TutorialRenderer& renderer, const MapView& view, bool full);
        void DrawFullMap(TutorialRenderer& renderer);
        std::string EncodeExplored() const;
        void DecodeExplored(const std::string& text);
        // Reward chests in the outer regions (spots from WorldSet::ChestSites).
        void CreateChests();
        std::string EncodeChests() const;
        // Loot still lying on the ground (chest rewards, drops, the starter cache), kept in saves.
        std::string EncodeLoot() const;
        void DecodeLoot(const std::string& text);
        void DecodeChests(const std::string& text);
        bool OpenNearbyChest();
        std::vector<Actor> chests;
        std::vector<int> chestRegions;
        std::vector<char> chestOpened;
        std::string chestState; // '0'/'1' per chest, applied when the chests are (re)created

        // Fast-travel waystones and region quests (FirstLevelTravel.cpp). Waystone activation and quest
        // progress live in world.memories / world.events, so they are saved with the world state.
        struct Waystone
        {
            Actor actor;
            std::wstring name;
            int village, region;
        };

        struct QuestBoard
        {
            Actor actor;
            int region;
        };

        std::vector<Waystone> waystones;
        std::vector<QuestBoard> questBoards;
        bool travelOpen = false;
        void CreateTravelSites();
        bool WaystoneActive(size_t index) const;
        std::vector<size_t> TravelDestinations() const;
        void UpdateWaystones();
        bool TravelInteract();
        void TravelKey(unsigned char key);
        void TravelTo(size_t index);
        void DrawTravelMenu(TutorialRenderer& renderer);
        int TravelRowAt(Vec2 position) const; // -1 none, -2 outside the panel

        // Village shops (FirstLevelShop.cpp): opened from a merchant's dialogue. Row 0 is the potion,
        // then the day's equipment; the right side sells equipment from the bag.
        struct ShopOffer
        {
            EquipmentItem item;
            bool potion = false;
            int slot = 0;
            int price = 0;
            bool soldOut = false;
        };

        std::string shopMerchant; // storyId of the merchant whose shop is open; empty when closed
        int shopSide = 0, shopRow = 0;
        const Resident* ShopKeeper() const;
        void OpenShop(const Resident& merchant);
        void CloseShop();
        static int EquipmentValue(const EquipmentItem& item);
        static int ShopSellPrice(const EquipmentItem& item);
        int ShopPrice(const Resident& merchant, int base) const;
        int PotionPrice(const Resident& merchant) const;
        std::vector<ShopOffer> ShopOffers(const Resident& merchant) const;
        std::string ShopSoldKey(int village, int slot) const;
        std::vector<int> ShopSellable() const;
        void ShopBuy(size_t row);
        void ShopSell(size_t row);
        void ShopKey(unsigned char key);
        void UpdateShop();
        int ShopSellOffset() const;
        int ShopRowAt(Vec2 position, int& side) const; // -1 none, -2 outside the panel
        void ShopClick(Vec2 position);
        void DrawShop(TutorialRenderer& renderer);

        // Village economy (FirstLevelEconomy.cpp): daily income and taxes, the treasury each village keeps
        // them in, and the technologies its chief buys. The state lives in world.villages.
        struct Treasury
        {
            Actor actor;
            int village;
        };

        std::vector<Treasury> treasuries;
        int treasuryOpen = -1; // village whose treasury panel is open
        void CreateTreasuries();
        const Resident* VillageChief(int village) const;
        std::wstring VillagePlanText(int village) const;
        void UpdateVillageEconomy();
        bool TreasuryInteract();
        void CloseTreasury();
        void UpdateTreasuryPanel();
        void TreasuryClick(Vec2 position);
        void DrawTreasuryPanel(TutorialRenderer& renderer);

        // Treasury raids by raiders and by the player (FirstLevelRaid.cpp).
        bool raidAlarm = false;     // raiders are close to the treasury they march on
        int playerRaidVillage = -1; // treasury the player is breaking into
        float playerRaidTime = 0;
        const Treasury* TreasuryOf(int village) const;
        Vec2 TreasurySpot(const Treasury& treasury) const;
        int ResidentHealthLimit(const Resident& npc) const;
        int DefenderDamage(const Resident& npc) const;
        bool PlayerWanted(int village) const;
        bool StartTreasuryRaid(int village, bool nearby);
        void SettleRaiderDeath(Resident& npc, bool byPlayer);
        void UpdateTreasuryRaids();
        bool UpdateTreasuryRaider(Resident& npc, float step);
        bool DefendVillage(Resident& npc);
        bool ResolveDefenderHit(Resident& npc);
        void ReviveRaiders();
        void StartPlayerRaid(int village);
        void UpdatePlayerRaid(float dt);
        void DrawPlayerRaid(TutorialRenderer& renderer);
        void ArriveAt(Vec2 destination);
        std::string RegionQuestStage(int region) const;
        int RegionQuestKills(int region) const;
        bool RegionQuestReady(int region) const;
        bool RegionQuestInteract();
        void RegionQuestKill(Vec2 position);
        void AppendRegionQuestLines(std::vector<QuestLine>& lines) const;
        static const wchar_t* RegionQuestTitle(int region);
        static int RegionQuestTarget();
        void Panel(TutorialRenderer& renderer, float x, float y, float width, float height);
        void EffectQuad(TutorialRenderer& renderer,
                        Vec2 centre,
                        Vec2 size,
                        int material,
                        Color color,
                        float angle = 0);
    };
} // namespace tutorial
