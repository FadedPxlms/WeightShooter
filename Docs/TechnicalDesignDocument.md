# WeightShooter — Technical Design Document
### Multiplayer Extraction-Action Shooter (Dark Cyberpunk / Prometheus-Industrial)

**Status:** Pre-production, greenfield repo (no `.uproject` existed prior to this document).
**Author role:** Principal TD / Senior Gameplay Engineer / Multiplayer Engineer / Systems Designer.
**Engine assumption (stated, not verified against an installed engine in this environment):** Unreal Engine **5.4**.
Rationale: State Tree, Smart Objects, Gameplay Message Subsystem, Mass-adjacent tooling and GAS are all production-grade by 5.4. UE 5.5/5.6 add an official Motion Matching plugin and further Iris maturity, but 5.4 is the more battle-tested baseline for a first commercial ship. Treat every "5.5+" callout below as version-dependent — verify against your actual installed engine before committing to it.

This document intentionally overrides any prior tool/architecture assumptions and evaluates the project from zero.

---

## 0. Non-Negotiable Assumptions (stated up front, not hidden in "it depends")

1. **Dedicated server is the shipping topology.** Listen server exists only as a local dev convenience, never as a production path, because the moment persistent stash/currency/progression exist, a listen-server host is a live cheat vector (host has full memory access to server-authoritative state).
2. **The client never has authority over anything that persists.** Not inventory, not currency, not XP, not extraction success. Full stop. This is the single rule most extraction-game clones violate and it is the rule most responsible for dupe/cheat scandals in the genre (see: multiple shipped extraction titles that had to hotfix economy wipes).
3. **C++ owns systems and rules. Blueprint owns tuning, content wiring, and juice.** Nothing about "performance" justifies moving designer-facing tuning into C++; nothing about "designer iteration" justifies moving replication/validation/economy logic into Blueprint.
4. **Replication is designed at the same time as the feature, not bolted on after.** Every system section below states its replicated properties and RPCs before behavior.
5. **You are a solo developer using AI coding assistants.** The roadmap is written for one person, not a studio. Anything that assumes a dedicated network programmer, a dedicated animator, and a dedicated backend engineer working in parallel has been rejected in favor of sequenced, dependency-ordered solo work.

---

## STEP 1 — The Game Loop

### 1.1 Loop narrative

**Pre-match (Hub):** Player is in a persistent, instanced personal hub (not a shared social space for MVP — shared hubs are a post-launch feature, see Step 14 scope creep risk). From the hub: manage stash, assemble a loadout (weapon + attachments + backpack + consumables + quick slots), spend currency at vendors, view character/account progression, select a mission/map, queue for deployment.

**Deployment:** Client requests deployment with a chosen loadout. **Server validates the loadout against the authoritative stash** (client cannot claim to bring an item it doesn't own — this is the first anti-cheat boundary in the loop). On validation success, server either allocates a dedicated server session (production) or transitions the current server (small-scale/dev) into the match map with players seamlessly traveled in.

**In-raid:** Player spawns at a server-selected spawn point (never client-selected — prevents spawn-camping loot exploits). Player traverses the map (sprint/slide/mantle/vault/climb/grapple), fights AI and other player squads, loots containers and bodies, manages stamina against sprint/grapple/climb costs, and pushes toward one of several extraction zones once ready or once objectives are met.

**Combat & downed state:** Damage is server-authoritative. Health reaching zero puts a player in **Downed** (not instant death) — bleed-out timer runs, teammates can revive (channel, interruptible by damage), player can self-revive if the perk/item is equipped (limited, expensive — a balancing lever, not a baseline right). If the bleed-out timer expires or no teammate is present, the player dies: their carried loot becomes a **lootable corpse actor** in the world (not returned to stash), and they are moved to **spectator mode** watching their squad.

**Extraction:** Player enters an extraction volume, server starts a countdown, extraction can be **contested** (an enemy player entering the same or a rival zone can interrupt/fight over it), and on countdown completion the server removes the player from the match and **queues their carried inventory for stash-merge** — this merge happens server-side, after the match server hands off a signed/validated payload to the persistence layer (SaveGame in prototype, backend service in production). The client never writes its own reward.

**Failure states:** Player dies without extracting → loses everything carried into/looted during the raid except items explicitly flagged "insured" (a designed exception, not a special case sprinkled ad hoc) and except **account/character XP**, which is granted incrementally during the raid (not only on extraction) so death still has *some* forward progress — this is a deliberate design decision to reduce the "wasted 40 minutes" rage-quit factor common in the genre.

**Post-match:** Server-side reward calculation (loot value, survival bonus, extraction bonus, XP) is computed once, on the server, from the authoritative record of what the player actually extracted with — never from client-reported values. Rewards are merged into persistent stash/progression. Player returns to hub.

**Progression feedback loop:** Character leveling unlocks perk slots / passive stat improvements (stamina regen, carry weight, revive speed) — never raw combat power inflation that would make new players unable to fight veterans (extraction games live or die on new-player retention; vertical power creep from leveling is a top reason these games lose their playerbase). Weapon proficiency unlocks attachments/skins, not damage. Base upgrades unlock crafting/vendor tiers. This keeps the loop's "repeatability hook" centered on loot/skill/knowledge rather than a gear-score treadmill.

### 1.2 System separation

| Category | Systems |
|---|---|
| **Match systems** | Extraction Manager, spawn selection, loot population, AI spawn director, dynamic events, match phase state machine, match timeout |
| **Persistent systems** | Stash, currency, character/account progression, base upgrades, save/backend persistence, vendor state |
| **Character systems** | Health, stamina, movement/traversal, grapple, downed/revive, inventory/equipment carried this raid |
| **Combat systems** | Weapon firing, damage calculation, hit detection, recoil/spread, ammo/reload, status effects |
| **World systems** | Loot containers, extraction zones, destructible/interactive props, environmental hazards |
| **Online systems** | Session/matchmaking, connection flow, replication, RPCs, join-in-progress, reconnection |
| **Presentation systems** | HUD, inventory UI, stash UI, animation, VFX/audio feedback, killcam/spectator |

### 1.3 Design conflicts / missing decisions you must resolve before writing code

These are real conflicts in the brief as written — resolve them now, not mid-development:

1. **"Persistent rewards" vs. "loss on death"** — you must define *exactly* which categories of progress survive death (XP: yes, partial; raw loot: no, unless insured; equipped loadout you deployed with: define an insurance/buy-back system explicitly, don't leave it implicit).
2. **Third-person vs first-person is not a detail, it's an animation-cost and camera-architecture decision made once, early.** Recommendation below (Step 4) is third-person-primary with an ADS first-person camera blend (cheaper than full dual-perspective animation, and matches TLOU-style presentation the brief already references for backpacks).
3. **"Multiplayer enemies and NPCs"** — decide squad size (recommend 3–5 for MVP; extraction PvPvE with more than that multiplies netcode/AI cost non-linearly) before any system design, because it drives Replication Graph priorities, AI spawn budget, and server tick cost.
4. **Backpack system inspired by TLOU Online is a *slot+weight hybrid*, not a Tarkov-style spatial grid** — the brief's own reference point (TLOU Online) does not use a rotate-and-pack grid. Building a full spatial-grid inventory is 3–6 weeks of UI/UX work alone for a solo dev; it is the single most commonly underestimated system in fan-made extraction shooters. Decision made now: **slot + weight hybrid** (justified fully in Step 4.9).
5. **"Player base or hub"** — must decide now whether it's shared/social (adds a second persistent-networked-space problem, doubles your online-systems surface) or **instanced-per-player** (one extra map, no new netcode surface). Decision: **instanced hub for MVP**, shared social hub is an explicitly deferred post-launch feature.

---

## STEP 2 — Overall Architecture: Technology Evaluation

Format per technology: **Use? → Problem solved → Owning systems → Keep out → MP implications → Perf implications → Common mistakes → Alternative if inappropriate.**

| Technology | Use? | Problem Solved | Owning Systems | Keep Out | MP Implications | Perf Implications | Common Mistakes | Alternative |
|---|---|---|---|---|---|---|---|---|
| **C++** | Yes, primary | Systems, rules, replication, perf-critical loops | GameMode/State, components, replication, AI decision logic, inventory transactions, weapon firing | Level-specific tuning, one-off VFX timing | All authority-bearing code must be C++ so server logic can never be bypassed by editing a BP asset | Virtual call overhead is irrelevant next to replication/animation cost — don't obsess over micro-perf here | Writing gameplay *content* in C++ (level-specific hacks) instead of exposing data | Blueprint for the exposed tuning layer |
| **Blueprint** | Yes, scoped | Designer iteration, VFX/animation notify wiring, UI layout, level-specific scripting | Widget blueprints, anim BPs (event graph thin), weapon *child* BPs (data only), level blueprints (minimal) | Damage math, inventory transactions, RPC validation, anything that must be trusted | Never let a BP override a server-authoritative function without `BlueprintNativeEvent` guarding | BP graphs are slower for heavy per-tick math; irrelevant if kept to event-driven glue | "Blueprint bloat": entire gameplay systems built as BP graphs because it was faster to start | C++ base + BP data-only child |
| **Gameplay Ability System (GAS)** | Yes, selectively | Replicated attributes w/ prediction, cooldowns, tag-gated actions, status effects | Weapon fire/reload/ADS actions, Health/Stamina attribute sets, buffs/debuffs, grapple activation | Inventory item storage, UI layout, pure locomotion (leave to CMC) | Gives you prediction + replication for free *if* you follow the ability/effect pattern; violate it (call server functions directly bypassing GE) and you lose all the benefit | ASC tick cost is negligible at these player counts (dozens, not hundreds) | Wrapping *every* interaction (opening a door) in an ability — GAS overhead not worth it for non-networked-critical actions | Plain ActorComponent + RPC for simple, low-stakes interactions |
| **Gameplay Tags** | Yes, pervasive | Replicated, data-driven state identification (character state, weapon state, status, AI state) | Everywhere state needs to be queried without hard type checks | Don't use tags as a substitute for real data (e.g., don't encode numeric values into tag names) | Tag containers replicate efficiently via `FGameplayTagContainer` | Cheap; avoid extremely deep tag hierarchies that are rarely queried | Tag proliferation with no naming convention document | N/A — always use |
| **Actor Components** | Yes, default composition unit | Composition over inheritance for Health/Stamina/Interaction/Traversal/Grapple/Inventory | Character, AI pawns, loot containers | Don't put components on classes that never need the behavior (bloats replication/tick for no reason) | Components replicate independently — good for splitting relevancy/priority later | Each component = one more replicated object; keep count sane (~6–10 per character, not 30) | "One component per Trello card" over-decomposition | Plain member variables for truly simple/private state |
| **Subsystems (World/GameInstance/LocalPlayer)** | Yes | Global services without singletons: matchmaking client, save/load, HUD data brokers | Stash access (GameInstanceSubsystem in dev, backend proxy in prod), progression cache, audio/settings (LocalPlayer) | GameInstanceSubsystem exists client-side too — never store server-only secrets there | Cheap, engine-managed lifetime | None significant | Using a WorldSubsystem for data that must survive level transitions (use GameInstanceSubsystem instead) | Manager Actor spawned by GameMode, if per-match lifetime is actually correct |
| **Interfaces (UInterface)** | Yes | Decoupling: `IInteractable`, `IDamageable`, `ILootable` so components don't hard-cast to concrete classes | Interaction component, damage pipeline, AI targeting | Don't use interfaces where a Gameplay Tag query is simpler | None | None | Interface with 15 functions "just in case" | Direct casting only when the type is already guaranteed |
| **Data Assets / Primary Data Assets** | Yes | Static designer-authored definitions: Item, Weapon, Backpack, AI Archetype | Item/Weapon/Backpack/Loot definitions | Runtime-mutable state (ammo count, durability) — that's an *instance*, not the asset | Never replicated directly — replicate a reference (soft path / registry ID) resolved via Asset Manager on each machine | Loaded via Asset Manager's async/primary asset rules — avoids load hitches | Storing "current ammo" on the weapon Data Asset (mutates the asset for everyone) | Data Table, if the data is flat/spreadsheet-like and doesn't need per-row Blueprint logic |
| **Data Tables** | Yes, for flat data | Loot tables, damage-type multipliers, XP curves-as-rows, spawn tables | Loot roll tables, AI archetype stat rows | Anything needing per-entry behavior/graphs (use Data Asset instead) | Referenced by row name (FName) — keep row names stable, never rename after data is live | Cheap to load, CSV-importable — good designer workflow | Data Table row struct bloat mixing 5 unrelated concerns in one table | Primary Data Asset for anything with per-item logic |
| **Asset Manager** | Yes, mandatory | Async loading, Primary Asset Type/ID registry for all Item/Weapon/Backpack/AI Data Assets | Central registry for every data-driven definition | Don't bypass it with hard object references to Data Assets from code (creates load-order coupling) | N/A | Prevents load hitches from synchronous loads of large data sets at runtime | Not configuring Primary Asset Rules → everything loads eagerly, bloating memory | N/A — this is foundational, always configure it |
| **Enhanced Input** | Yes, mandatory in UE5 | Input mapping contexts per context (on-foot, ADS, inventory UI, vehicle if any) | PlayerController pushing/popping Input Mapping Contexts | Business logic in input triggers — input should call component functions, not contain logic | Purely local/client-side, no MP implication itself | Negligible | Putting gameplay logic inside Input Action bindings instead of delegating to components | N/A |
| **Gameplay Message Subsystem** | Yes | Decouples UI/audio/VFX listeners from gameplay actors (loot pickup, downed state changed, extraction started) | HUD notifications, damage numbers, audio triggers | Don't use it for server-authoritative state transfer (it's a broadcast bus, not a replication mechanism) | Local-only broadcast; still must be triggered from replicated state changes (OnRep) so all clients agree | Negligible; a broadcast bus, not a tick cost | Using it to *replace* replication instead of *reacting to* replication | Direct delegate binding, if only one listener ever exists |
| **State Trees** | Yes, for AI | Hierarchical AI state (patrol → investigate → combat → search → flee), integrates with tag-driven states | Combat AI decision layer | Don't use for low-level movement (that's still Nav/CMC) | AI decision runs server-only; State Tree itself isn't replicated, only its *effects* (movement, animation tags) are | More efficient evaluation model than BT's tree-walk for wide state machines; still server-only cost | Treating State Tree like a BT 1:1 port instead of using its state-and-transition model | Behavior Tree, if you are meaningfully more experienced with BT and the timeline is tighter (valid, documented fallback — see Step 4.11) |
| **Behavior Trees** | Fallback only | Same problem as State Tree, older/more documented tooling | Simple guard/patrol archetypes if not using State Tree for everything | Complex multi-axis decisions (State Tree scales better) | Server-only | BT tree-walk cost is fine at extraction-game AI counts (dozens, not hundreds) | Giant single BT trying to handle every archetype | State Tree (recommended primary) |
| **Environment Query System (EQS)** | Yes | Cover point / flank point / retreat point scoring for AI | Called from State Tree tasks | Don't run EQS every tick — cache/cooldown queries | Server-only, can spike if queried too densely — throttle per-AI query interval | Uneven EQS query scheduling is the #1 AI perf killer in shipped UE games | Simple distance checks for trivial archetypes (e.g., stationary turret) |
| **Smart Objects** | Yes, moderate scope | AI-usable cover markers, ladders, guarded-loot anchors, AI grapple-analog traversal points | AI interaction with world geometry | Player-facing interactions (use plain Interaction Component/interface instead — Smart Objects add overhead you don't need for players) | Server-authoritative claim/release of slots prevents two AI compete-stalling on one object | Registry lookup cost is fine at this scale | Using Smart Objects for player interactions "because it's the new hotness" | Plain interaction volumes for player-only interactions |
| **Motion Matching** | **No, defer** | Higher-fidelity locomotion blending | N/A for MVP | — | Requires a large captured/curated pose database — a production-stage investment, not a vertical-slice one; also heavier animation-runtime cost | Solo devs adopting Motion Matching before they have blendspace-based locomotion "good enough" burn weeks curating pose data with no fallback | Using it post-vertical-slice as a locomotion-quality pass, not a foundation | **Linked Anim Layers + curated blendspaces** for MVP (below) |
| **Linked Animation Layers** | Yes | Weapon-specific overlay anim sets (rifle/pistol/melee) layered on shared locomotion | Character AnimBP + per-weapon-archetype linked layer BPs | Don't put gameplay logic in linked layers — animation only | Anim state is a function of replicated Gameplay Tags/enums (weapon type, ADS bool, stance) — client-predicted, not RPC-driven | Cheaper than N full duplicate AnimBPs | Duplicating locomotion state machine per weapon instead of sharing the base layer | Single monolithic AnimBP (acceptable only if weapon variety stays very small — it won't) |
| **Modular Gameplay Features (Game Feature Plugins / Lyra-style Experiences)** | **No, defer** | Hot-swappable, DLC-style modular content | Post-launch live-ops content | MVP/vertical slice — this is over-engineering for a single map, one dev | None yet | Adds real architectural overhead (Experience assets, Game Feature Actions, plugin boundaries) with zero payoff until you have multiple maps/modes shipping independently | Adopting the full Lyra Experience/Game Feature stack "because Epic's reference project does it" for a one-map vertical slice | Plain GameMode + DataAsset-driven match config now; revisit when you have 3+ maps/modes shipping on independent cadences |
| **CommonUI** | Yes | Gamepad/keyboard-mouse focus navigation, input-action-bound buttons, activatable widget stack management | HUD, inventory, stash, menus | Simple always-on HUD elements with no navigation needs (plain UMG is fine there) | None directly; helps you avoid reinventing focus/back-stack logic for inventory & stash screens | Negligible | Using CommonUI's activatable-widget stack for *every* widget including trivial HUD overlays | Plain UMG UserWidget for HUD elements with no navigation state |
| **SaveGame objects** | Yes, **prototype only** | Local persistence during solo development and offline testing | Dev-time stash/progression prototype | **Never the production persistence authority once real players are involved** — trivially editable client-side | If used past prototype, a "server" running on the player's own machine (listen server / standalone) has zero real authority — this *is* the dupe/cheat vector | Fast to implement; that speed is exactly why it's tempting to leave in production — don't | Backend service + database (below) |
| **Backend / database services** | Yes, **production** | Authoritative stash/currency/progression that a dedicated server (not a listen-server host) writes to after server-side validation | Stash Subsystem (backend-backed in prod), progression subsystem | Never called directly by clients — only your dedicated server process calls the backend | This is the actual anti-dupe boundary; a database transaction (or a serialized, versioned document store) with server-only write credentials | I/O-bound, not CPU-bound; batch writes, don't write on every pickup | Building your own MMO-grade backend from scratch before you need it | Epic Online Services (EOS) player data storage / a small self-hosted service (Node/Go + Postgres or DynamoDB) fronted by your dedicated server only |
| **Replication Graph** | Defer to post-vertical-slice | Scalable relevancy/priority for actor replication at higher actor/player counts | Loot actors, AI actors, once counts get large | Don't build a custom RepGraph node graph before you've profiled that default replication is actually your bottleneck | Real win only once actor counts exceed what default replication handles cheaply (dozens of AI + loot actors per raid can still be fine on default replication for MVP) | Adopting RepGraph day one instead of after profiling is premature optimization | Default `UNetDriver` replication with sane `NetUpdateFrequency`/relevancy for MVP |
| **Iris Replication** | **No, defer** | Next-gen replication system (still stabilizing across 5.x) | N/A for MVP | Migration cost from legacy replication is non-trivial; don't take on an engine-subsystem migration risk mid-project | Unproven ROI at your scale | Chasing "the new replication system" before shipping a vertical slice on the proven one | Legacy replication (proven, documented, matches 99% of tutorials/Answers you'll need while debugging solo) |
| **Online Subsystem** | Yes — **EOS** | Sessions, matchmaking, cross-platform friends/presence, free | All session/connection flow | Don't hand-roll your own matchmaking server before EOS sessions prove insufficient | Cross-platform, no per-platform SDK gate to get a dedicated server test running this week | Session search/create calls are infrequent, no perf concern | Wiring Steamworks first "because Steam is the target platform" — adds SDK/App ID setup friction before you have a game to test | Steamworks OSS as an additive platform layer later, same session interface |
| **Dedicated Servers** | Yes, mandatory, from week 1 | Server authority, anti-cheat boundary, the whole economy's trust root | All match sessions in production | — | This *is* the multiplayer architecture, not an add-on | Standalone dedicated server process is lighter than listen server (no local player rendering) | Not standing up a `-server` build until "later" — you'll discover authority bugs (things quietly relying on client having authority) far too late | N/A |
| **Listen Server** | Dev convenience only | Fast local iteration (one process, two windows) | Local playtesting only | Never ship this as the multiplayer mode for anything with persistence | Host has client-equivalent authority == host can cheat | Cheaper to iterate with early | Using listen server results as a signal that "multiplayer works" for economy-bearing features | Dedicated server for anything touching persistence/economy, even in testing |

---

## STEP 3 — Technical Boundaries (Where Responsibilities Live)

| Class / Layer | Owns | Never contains |
|---|---|---|
| **GameInstance** | Cross-level persistence during a client session, EOS session interface handle, subsystem host, travel data | Match-specific state (belongs to GameMode/GameState), server-only economy data |
| **GameMode** | **Server-only.** Match rules, spawn selection, match phase state machine, win/loss/extraction resolution authority, player join/leave handling | Anything read by clients directly (GameMode doesn't exist on clients — don't design UI that assumes it does) |
| **GameState** | Replicated match-wide state: match phase, extraction zone states, server time remaining, alive-player roster | Per-player private data (inventory contents) — that's PlayerState/Character, not GameState |
| **PlayerController** | Input, camera, client-only UI ownership, RPC gateway from client intent → server validation (the controller is the trust boundary for input) | Persistent data (belongs to PlayerState), gameplay state that must survive across characters (also PlayerState) |
| **PlayerState** | Replicates to all clients: player identity, score/rank-visible-to-others, **the Ability System Component** (survives character death/respawn — this is the standard GAS multiplayer pattern), account-level progression cache for the session | Server-only secrets, raw backend credentials |
| **Character / Pawn** | Per-life state: health/stamina *attribute set* (via ASC on PlayerState), movement, mesh, carried-this-life inventory contents, animation | Anything that must survive character destruction (downed → death destroys the pawn; loadout/currency must already live on PlayerState/backend, not the Character) |
| **Components** | Composed behavior (Health, Stamina, Combat, Weapon, Inventory, Equipment, Interaction, Traversal, Grapple) | Global/service-style state — that belongs in a Subsystem |
| **World Subsystem** | Per-level services with a natural map lifetime: Extraction Manager helper queries, AI spawn director bookkeeping | Data that must survive a level transition (hub → raid → hub) |
| **GameInstance Subsystem** | Cross-level services: Stash Subsystem (dev-local), Progression Subsystem cache, EOS session client wrapper | Server-authoritative writes without validation — even in dev, route "writes" through one funnel function so swapping to a backend later is a one-file change |
| **Local Player Subsystem** | Client-only, per-local-player UI state: input mapping context stack, HUD visibility settings | Anything gameplay-authoritative |
| **SaveGame classes** | **Dev/offline-only** persistent blob: stash contents, progression, settings, for solo iteration before backend exists | Anything you'd be upset to see edited by a text hex editor — i.e., don't leave this as production truth |
| **Gameplay Abilities** | Activation rules, cost/cooldown, prediction windows for weapon fire/reload/grapple/dodge | Long-term persistent data |
| **Gameplay Effects** | Attribute modification, status effects, duration/period logic | Anything needing to persist past the current life/session |
| **Data Assets** | Static designer-authored definitions | Any field that changes at runtime for a specific instance |
| **UI View Models** | Client-only projection of replicated/backend state for widgets to bind to, decoupled from actor references | Any authority — a ViewModel never grants itself state, it only mirrors it |
| **Backend services** | Source of truth for stash/currency/progression once you leave prototype | Anything reachable directly by a game client — only your dedicated server talks to it |

**Server-only classes:** GameMode, Extraction Manager (server logic half), AI Controllers' decision-making, Inventory transaction validation functions.
**Replicated (server owns, clients receive):** GameState, PlayerState, Character transform/animation state, Health/Stamina attributes, Inventory contents (via `FFastArraySerializer`), extraction zone state.
**Client-local only, never replicated:** Camera state, input mapping contexts, HUD widgets, client-side cosmetic prediction (recoil kick visual smoothing, etc. — the *authoritative* recoil/spread values are still server-validated).
**Never contains persistent data:** Character/Pawn instances (they die), GameState (resets every match), World Subsystems (map-scoped).

---

## STEP 4 — Main Systems Design

### 4.1 Multiplayer Foundation

- **Connection flow:** Client → EOS session search/join → `ClientTravel`/`ServerTravel` to dedicated server → `PlayerController::PostLogin` (server) validates loadout against Stash Subsystem/backend before allowing the pawn to fully spawn combat-ready (spawn as "loading" state until validated).
- **Session flow:** Hub is a persistent EOS session per player (or a lightweight non-networked local level — see 1.3 decision: instanced hub). Raid deployment creates/joins a dedicated server session sized to squad configuration.
- **Server authority:** every state mutation with gameplay consequence originates from a server-executed function. Client calls `Server_RequestX` RPCs; server validates; server mutates replicated state; clients react to `OnRep_`.
- **Ownership:** Character/Pawn owned by its controlling PlayerController; loot containers/AI owned by the server (no owning connection, relevancy-based replication); weapon actors owned by the wielding Character.
- **RPC strategy:** `Server_*` (reliable, validated) for intent; `Multicast_*` (mostly unreliable) only for cosmetic effects (muzzle flash, impact FX) never for state; **prefer replicated properties + `OnRep_` over RPCs for state changes** — RPCs are for *events*, replicated properties are for *state*.
- **Prediction:** Movement (built-in CMC prediction), GAS abilities (built-in ability prediction window), weapon fire is client-predicted cosmetically (immediate muzzle flash/animation) but damage is server-confirmed only.
- **Relevancy/Dormancy:** loot containers and downed-player corpses go dormant once their state stabilizes (`DORM_DormantAll` after initial replication burst); AI relevancy scoped to squad-proximity to reduce bandwidth for distant encounters.
- **Join-in-progress:** supported for the hub trivially (always mid-session); raids: decide explicitly — MVP recommendation is **no mid-raid joining** (keeps extraction fairness simple: a squad that loses a member plays down a player, matching genre convention). Revisit post-vertical-slice if squad-fill demand requires it.
- **Disconnect/Reconnection:** on disconnect mid-raid, server holds the player's Character in a "abandoned" state for a grace window (e.g., 60s) allowing reconnect to the same session; beyond that, treat as death-without-extraction (loot becomes lootable, per 1.1).
- **Anti-cheat boundaries:** every RPC handler validates range/cooldown/ownership server-side before mutating state, independent of what the client claims; log rejected RPCs as cheat-detection telemetry, don't silently no-op them.

### 4.2 Character Framework

Third-person-primary (justification: matches the TLOU-referenced presentation, cheaper animation cost than true dual first/third rigs, and traversal/grapple read far better in third person). ADS blends camera toward a tighter FOV/near-shoulder framing rather than swapping to a first-person mesh (cuts animation-set size roughly in half versus maintaining separate FP arms).

- **Character base class**: composition root holding Health/Stamina/Combat/Weapon/Inventory/Equipment/Interaction/Traversal/Grapple components; itself contains almost no gameplay logic (thin shell, per "don't make Character responsible for every system").
- **State**: represented via Gameplay Tags (`State.Alive`, `State.Downed`, `State.Dead`, `State.Spectating`) replicated via a single `FGameplayTagContainer` synced from PlayerState's ASC, queried everywhere instead of bespoke bools.
- **Input**: Enhanced Input actions routed from PlayerController into component function calls (`MoveComponent->RequestMove(...)`), never directly implementing gameplay in input callbacks.
- **Movement/Camera/Stamina/Health/Equipment/Interaction/Traversal**: see dedicated subsections below.
- **Death/Downed/Revive**: state machine detailed in 4.4.
- **Spectating**: on death, PlayerController possesses a lightweight `SpectatorPawn`-derived class cycling through alive squadmates' cameras (view-target switch, no new pawn spawn cost).

### 4.3 Shooting & Weapon Framework

**Architecture comparison:**

| Option | Dev Speed | Complexity | MP Reliability | Perf | Extensibility | Debug Difficulty | Solo Practicality | Verdict |
|---|---|---|---|---|---|---|---|---|
| One universal weapon Blueprint | Fast start | Balloons fast (giant branching graph) | Poor — hard to keep server-authoritative logic isolated | Fine | Terrible past 3 weapon types | Hard (spaghetti) | Tempting trap | Reject |
| One C++ base + BP children (data only) | Moderate | Low | Good | Good | Good | Good | Good | **Core of recommendation** |
| Weapon archetype subclasses (Hitscan/Projectile/Shotgun C++ subclasses) | Moderate | Low-moderate | Good | Good | Good — new archetype = new small subclass | Good | Good | **Core of recommendation** |
| Fully component-based weapon assembly (every behavior a swappable component) | Slow to build | High | Good once built | Good | Excellent | Harder to trace which component did what | Overkill for solo MVP | Reject for MVP, revisit if attachment system demands runtime part-swapping beyond stat modifiers |
| Data-driven weapon definitions (Primary Data Asset for stats) | Fast content iteration | Low | N/A (data layer, not logic) | Good | Excellent | N/A | Excellent | **Adopt alongside C++ base** |
| GAS-based weapon actions (fire/reload as Abilities) | Moderate | Moderate | Excellent (built-in prediction/cooldown/tags) | Good | Excellent | Moderate | Good | **Adopt for the action layer only** |

**Recommended hybrid:** `AWSWeapon` (C++ base actor) + archetype subclasses (`AWSWeapon_Hitscan`, `AWSWeapon_Projectile`) for the *firing method*, driven by a `UWSWeaponDefinition` (Primary Data Asset) for all tunable stats (damage, fire rate, spread curve, recoil curve, mag size), with **fire/reload/ADS implemented as Gameplay Abilities** granted on equip so they inherit GAS's cooldown/prediction/tag-gating for free and compose cleanly with stamina cost (sprint-cancels-reload, etc. becomes a tag requirement, not an if-chain).

- **Firing states**: Gameplay Tags (`Weapon.State.Idle/Firing/Reloading/Equipping`) drive both ability activation gating and AnimBP layer selection.
- **Ammunition/Reload**: ammo count lives on the **weapon item instance** (see 4.9 Item Instance vs Definition), replicated via the owning inventory's fast array entry; reload is an Ability with a duration matching the animation, server-confirms completion.
- **Recoil/Spread/Sway**: client-side *presentation* (camera kick, weapon-mesh sway) is locally simulated for feel; the *authoritative* spread cone used for hit resolution is computed server-side from the same deterministic curve so a modified client can't reduce its own spread.
- **ADS/Hip fire**: camera FOV/offset blend + spread multiplier from `UWSWeaponDefinition`, client-predicted, cosmetic only.
- **Attachments**: modify stats by referencing modifier structs on the weapon item instance (not new components at runtime — keeps replication simple: attachments are data, not actors).
- **Damage calculation**: server-only, `UWSWeapon::Server_ProcessHit` takes a validated trace/projectile result, applies `UWSDamageType`-tagged Gameplay Effect to target's ASC.
- **Surface impacts**: `PhysicalMaterial`-driven, cosmetic-only (Multicast, unreliable), never gameplay-affecting.
- **Hit registration**: hitscan uses a server-side trace *validated against a short server-side rewind* (lag compensation, 4.3 below) rather than trusting a client-reported hit location.
- **Lag compensation:** server keeps a short (≈1s) ring buffer of each character's collision capsule position/rotation; on `Server_ProcessHit`, rewind to the shooter's client-perceived time (bounded/clamped) before running the authoritative trace. This is the single most exploit-relevant piece of the weapon system — do not skip it for "later," because retrofitting lag comp after hit registration ships as naive server-side-only (no rewind) is a full rewrite of the damage pipeline.
- **IK/hand placement**: Two-Bone IK + Anim Layer per weapon archetype for grip pose; not gameplay-relevant, animation-only.
- **Weapon data organization**: one `UWSWeaponDefinition` Primary Data Asset per weapon, Asset-Manager-registered, referenced by ID from the item instance — never a hard object reference baked into save data.

### 4.4 Health, Damage, Downed, Revive

**GAS or plain components?** Decision: **GAS AttributeSets for Health/Stamina**, wrapped by thin `UWSHealthComponent`/`UWSStaminaComponent` facades that expose game-code-friendly server functions and Gameplay-Tag-driven state, while the actual replicated numeric attributes and their modification live in `UWSHealthSet`/`UWSStaminaSet` (`UAttributeSet` subclasses). Justification: you already need GAS for weapon abilities and status effects; putting Health in a hand-rolled component alongside a GAS-based Stamina/Weapon layer means two different replication/prediction patterns in the same character — real, measurable added complexity for no benefit. Using GAS end-to-end for all numeric-attribute gameplay state means one pattern to learn, one pattern to debug, and status effects (bleed, EMP slow, radiation-over-time — all fit the cyberpunk/industrial theme) come for free as Gameplay Effects.

- **Damage application**: `Server_ApplyDamage(Instigator, HitResult, DamageEffectSpec)` → `GameplayEffect` with a `Damage` modifier on target's `UWSHealthSet`, tagged with a `DamageType.*` tag for resistance/armor lookups.
- **Damage types**: Gameplay Tag-identified (`DamageType.Ballistic`, `DamageType.Fire`, `DamageType.EMP`, `DamageType.Melee`), resistance/multiplier table keyed by tag on the target's armor Data Asset.
- **Armor**: flat/percentage damage reduction Gameplay Effect modifier applied pre-Health-modifier (Attribute-based meta-attribute pattern: `IncomingDamage` meta-attribute → clamped/reduced → applied to `Health`).
- **Shields**: not in MVP scope (adds a second buffer with its own regen rules — defer; note as a clean post-MVP Attribute addition since the pattern already supports it).
- **Limb damage**: not in MVP scope (requires per-bone hit-zone multiplier table + more granular hit detection — real content-cost item, defer past vertical slice; the Hitscan trace system should still resolve hit *bone* now so this is a data-table addition later, not a re-architecture).
- **Downed state**: Health reaching 0 → Gameplay Effect grants `State.Downed` tag, disables weapon abilities (tag-blocked), starts a server-owned bleed-out timer (replicated float, countdown shown in UI via ViewModel), movement restricted to a crawl speed via a movement-mode/tag gate.
- **Bleed-out timer**: server `FTimerHandle`, on expiry → transition to `State.Dead`.
- **Revive interaction**: teammate uses Interaction Component on downed player → server-validated channeled ability (`GA_Revive`), interrupted if the reviver takes damage or the downed player dies first; on completion, server removes `State.Downed`, restores a partial Health value (design lever, e.g. 30%).
- **Interrupted revives**: channel ability listens for a `WaitGameplayEvent` (damage taken) task to cancel itself — standard GAS pattern, don't hand-roll a tick-based interrupt check.
- **Self-revive**: consumable item (limited charges), same ability with no reviver-required branch, gated behind an equipped item check — a deliberate balancing item, not a default capability.
- **Death**: destroys Downed state, spawns a server-owned `AWSLootableRemains` actor seeded with the dead player's carried-this-raid inventory (not stash), pawn destroyed, controller → spectator.
- **Lootable player remains**: plain loot container (same class as world loot containers, see 4.9) so you don't build two looting UIs.
- **Replicated UI feedback**: Health/Stamina current values and `State.*` tags are the only things Health system replicates broadly; bleed-out timer only replicates to the downed player + nearby teammates (relevancy-scoped) since nobody else needs it.

### 4.5 Stamina

- **Consumption**: sprinting, climbing, grappling, dodging each apply a per-second or per-action cost via a Gameplay Effect (periodic or instant) against `UWSStaminaSet`.
- **Regeneration**: delayed regen (Gameplay Effect with a duration-gated "regen delay" tag applied on any consumption, removed after N seconds of no consumption, at which point a regen `GameplayEffect` (infinite, periodic) ticks stamina back up).
- **Carry weight**: current backpack weight (see 4.9) applies a regen-rate and max-sprint-speed multiplier — read from Inventory Component, applied as an Attribute-based modifier, recalculated on inventory change (not every tick).
- **Status effects**: cyberpunk-appropriate stamina-affecting effects (exhaustion toxin, exosuit malfunction) are just more Gameplay Effects on the same Attribute — no special-casing needed because you chose GAS.
- **Server authority / client prediction**: stamina cost application predicted locally (instant UI feedback) via GAS's ability prediction, server-confirmed; a client that predicts a sprint it can't afford gets corrected (attribute rollback) — standard GAS behavior, don't fight it with custom rollback code.

### 4.6 Grappling Hook

**Architecture comparison:**

| Option | Dev Speed | Complexity | MP Reliability | Perf | Extensibility | Debug Difficulty | Verdict |
|---|---|---|---|---|---|---|---|
| Pure Character code | Fast | Low short-term, unmanageable long-term | Poor (entangles with movement code) | Fine | Poor | Hard once entangled | Reject |
| Pure Actor Component | Moderate | Moderate | Decent | Fine | Good | Moderate | Partial — good for trace/attach/cable, not for the physics itself |
| Pure Gameplay Ability | Moderate | Moderate | Good (cooldown/cost/tags for free) | Fine | Good | Moderate | Partial — good for activation/cost, not for sustained physics |
| Separate grapple actor (projectile-like) | Moderate | Moderate-high | Adds a second replicated actor's lifecycle to manage | Fine | Good | Harder (two actors to sync) | Reject — unnecessary actor lifecycle overhead for MVP |
| Custom Character Movement Component mode | Slower to start | High (CMC internals) | **Best** — movement prediction/reconciliation is what CMC exists for | Good | Good | Steeper CMC learning curve, but well-trodden (many shipped grapple implementations use exactly this) | Core of the physics |
| **Hybrid: Ability (activation/cost/cooldown) + Component (trace/target/cable-state) + Custom CMC movement mode (physics)** | Moderate | Moderate-high, justified | **Best** | Good | Best | Moderate | **Recommended** |

**Recommendation:** `GA_Grapple` (Ability) handles input gating, stamina cost, cooldown, and tag requirements (blocked while downed/reloading-if-designed-that-way). `UWSGrappleComponent` performs the target-acquisition trace (valid-surface channel check), holds attach-point state, and drives the cable/rope visual (Niagara ribbon or simple spline-driven cable mesh). The actual pulling/swinging motion is implemented as a **custom movement mode** (`MOVE_Custom` with a custom mode byte, e.g., `CMOVE_Grapple`) on a `UWSCharacterMovementComponent` subclass — because grapple motion needs to participate in the same prediction/reconciliation/root-motion pipeline as walking/falling, and fighting that pipeline from outside (pure component driving velocity) causes visible desync under packet loss.

- **Target acquisition**: camera-forward trace against a `Grapple.ValidSurface` trace channel/tag, server-validated distance/line-of-sight before granting attach (client requests, server confirms attach point — prevents grappling through walls via a spoofed client trace).
- **Pulling vs swinging**: both are velocity-integration rules inside the custom movement mode, selectable by design (auto-pull below a distance threshold, swing/pendulum above).
- **Detachment**: input release or reaching attach point transitions CMC back to `MOVE_Falling`.
- **Cooldown/stamina interaction**: enforced at the Ability layer before the component is even allowed to fire a trace.
- **Fall damage interaction**: grapple detach applies the same fall-damage-mitigation rule as a normal landing (velocity-based, computed once in the landing handler, not duplicated).
- **Replication/Prediction**: standard CMC networked movement (the whole reason to use a custom movement mode instead of a bespoke component-driven physics hack) — you get client prediction + server reconciliation "for free" the same way default Character movement does.
- **Exploit prevention**: server validates attach point reachability and surface tag before honoring the ability activation; never trust a client-reported attach location.

### 4.7 Advanced Traversal

| Concern | Owner |
|---|---|
| Sprint, walk, crouch, basic jump | `UCharacterMovementComponent` built-ins (don't reinvent) |
| Slide, mantle, vault, climb (custom locomotion states) | `UWSCharacterMovementComponent` (subclass) custom movement modes |
| Detection (can-mantle/can-vault trace logic, ledge detection) | `UWSTraversalComponent` (runs traces, decides *if* a transition is legal, tells the CMC subclass to enter the mode) |
| Root motion for mantle/vault/climb starts | Anim montages authored with root motion, played via the CMC subclass's custom mode entry |
| Foot/hand alignment onto the actual ledge geometry | **Motion Warping** (warp targets computed by `UWSTraversalComponent` from the detection trace, consumed by the anim montage's Motion Warping notify) |
| Traversal interruption (shot mid-mantle) | Movement mode forcibly reverts to falling/walking on any incoming damage above a threshold, handled in the CMC subclass |
| Network prediction | Inherent to being CMC custom modes — this is *the* reason not to implement mantle/vault as a pure animation-driven root-motion-on-a-timer hack outside CMC |
| Animation state sync | Gameplay Tags mirrored from CMC custom mode enum, replicated compressed movement mode byte (standard CMC replication, no extra bandwidth cost) |

**Why CMC-first**: motion warping + root motion + prediction all assume the Character Movement Component is the single source of truth for "where is this pawn and what is it currently doing." Building traversal as a bag of Gameplay Abilities that directly set actor location fights the CMC's reconciliation every single frame and is the most common cause of "traversal works until you have >150ms latency" bug reports in solo-dev UE projects.

### 4.8 (continued in 4.9 below — Inventory is the largest subsystem)

### 4.9 Inventory, Backpack & Equipment

**Model comparison:**

| Model | Dev Speed | Complexity | MP Reliability | Player Clarity | Fits TLOU-style brief? | Verdict |
|---|---|---|---|---|---|---|
| Spatial grid (Tarkov-style, rotate/pack) | Slow (weeks of UI alone) | High | Hard (many small transactional edge cases: rotation, partial overlap) | High skill ceiling but steep onboarding | Not what TLOU Online actually does | Reject for MVP |
| Pure weight-only (no slots) | Fast | Low | Easy | Can feel shapeless ("why can't I carry 40 bandages") | Partial fit | Reject alone |
| Pure fixed-slot (fixed inventory grid of identical slots) | Fast | Low | Easy | Simple but doesn't support "bigger backpack = more capacity" progression hook | Partial fit | Reject alone |
| **Slot + Weight hybrid**: fixed equipment slots (primary/secondary holster, quick slots, attachment slots) **plus** a weight-capacity backpack pool for general loot | Moderate | Moderate | Easy — capacity check is one number compare, not geometry | High clarity, and backpack-tier upgrades are a legible, sellable progression hook (bigger backpack = play loop reward, literally the brief's TLOU reference) | **Best fit** | **Recommended** |

**Recommendation rationale**: the brief explicitly asks for "backpacks inspired by TLOU Online," and TLOU Online's actual backpack system *is* a slot+capacity model, not a spatial grid — so this isn't just the pragmatic solo-dev choice, it's the more accurate execution of the stated reference.

- **Backpack sizes/capacity**: `UWSBackpackDefinition` (Primary Data Asset) defines a weight capacity float + fixed quick-slot count; equipping a bigger backpack (a lootable/equippable item itself) raises capacity — a legible upgrade path.
- **Holsters/equipped weapons**: fixed slots outside the weight pool (primary, secondary, melee) — weapons you're wielding don't compete with loot weight, matching most extraction games' expectations and avoiding "why is my equipped rifle eating my loot budget" confusion.
- **Quick slots**: fixed count, fast-access consumables (grenades, meds), also outside general weight pool.
- **Consumables/ammo/attachments/stackables**: live in the weight-pooled backpack grid as **stack entries**, not individual actors — stack = `{ItemDefinitionID, Quantity, InstanceData[]}`.
- **Unique items**: `Quantity` forced to 1, `InstanceData` carries a GUID + mutable fields (durability, current ammo, attachment list).
- **Item Definition vs Item Instance** (critical anti-dupe design point): **Definition** = static Primary Data Asset (name, icon, base stats, weight, stack limit) — shared, immutable, referenced by ID. **Instance** = a lightweight struct/`UObject` holding `{DefinitionID, UniqueInstanceGUID, MutableState}` that actually moves between containers. **You never copy an Instance to "duplicate" a transfer — you move it (remove from source, add to destination) inside one server-side transaction function.** This single rule is what prevents 90% of inventory dupe exploits.
- **Item transfers/loot containers/player looting**: every transfer request is `Server_RequestTransferItem(SourceContainerID, DestContainerID, InstanceGUID, Quantity)`. Server looks up both containers (must be currently "open"/in-range for the requesting player — validated, not trusted), checks destination capacity, performs an atomic remove-then-add, replicates via `FFastArraySerializer` delta to both containers' observers, and only then acknowledges. **If any validation step fails, nothing moves — no partial transfers.**
- **Dropping items**: same transaction pattern, destination is a newly spawned or existing world container at the player's location (server-chosen location, not client-reported).
- **Drag-and-drop UI**: purely a client-side *intent* generator — the widget never mutates its bound data directly; it always sends the transfer RPC and waits for the replicated container to update before showing the item moved (optimistic UI allowed for feel, but authoritative state always wins on conflict).
- **Replicated inventory changes**: `TArray<FWSItemInstance>` wrapped in `FFastArraySerializer` per container (`FWSInventoryList`) so only changed entries replicate, not the whole array every tick.
- **Transaction validation**: centralize in one function per operation type (`Server_Transfer`, `Server_Drop`, `Server_Consume`, `Server_Equip`) — never scatter inline mutation across UI callbacks.
- **Item persistence/serialization**: on extraction, the raid-local `FWSInventoryList` is serialized into the same `FWSItemInstance` array format the Stash Subsystem stores — one shared struct format between "raid inventory" and "stash," so extraction is a data *move*, not a data *transform*.
- **Preventing duplication exploits**: (1) move-not-copy transactions, (2) server-only container mutation, (3) idempotent transaction IDs on the RPC so a resent/replayed client request can't double-apply, (4) server-side capacity/ownership re-validation even though the client UI already prevents illegal drags (client-side checks are UX only, never trust).

### 4.10 Extraction Match System

**Match phases** (replicated enum on GameState, `EWSMatchPhase`: `Preparing → InProgress → ExtractionActive → Debrief`):

1. **Deployment**: server picks spawn points from a pre-tagged pool (weighted by squad, spaced to avoid instant contact) — never client-selected.
2. **Loot population**: server seeds loot containers from Data-Table-driven loot tables at match start (seeded RNG stored so a desync-detection check is possible later, not required for MVP).
3. **AI spawning**: AI Spawn Director (World Subsystem) spawns archetypes from a budget curve over match time, despawns/pools AI far from any player to control actor count.
4. **Dynamic events** (optional MVP+1 scope): server-triggered scripted moments (alarm, environmental hazard) — timeline-driven, not player-triggered-and-trusted.
5. **Extraction zones**: volumes tagged in the level, server tracks occupancy, starts a countdown when a valid player (or squad, design lever) is inside and not in combat-lockout (optional anti-cheese rule: recent damage taken/dealt resets countdown).
6. **Contested extraction**: an enemy player entering an active countdown zone (or a rival zone in range) can fight over it — no special netcode, this falls out of normal combat + zone-occupancy tracking already described.
7. **Extraction countdown → success**: on completion, server calls `ExtractionManager::Server_ExtractPlayer(PlayerState)`, which snapshots the player's current `FWSInventoryList`, removes the pawn from the match, and queues the snapshot for stash-merge.
8. **Death/failure**: handled per 4.4 — remains spawned, no stash-merge for that player.
9. **Disconnect**: grace window then treated as failure (4.1).
10. **Match timeout**: GameState countdown reaching zero force-fails all remaining non-extracted players (or triggers a forced-evac sequence, design lever).
11. **End-of-match processing / reward calculation**: server-only function, input is *only* the authoritative snapshot taken at extraction — never a client-submitted "here's what I extracted with" payload.
12. **Transfer into persistent storage**: `ExtractionManager` (server) calls `StashSubsystem::Server_MergeExtractedInventory(PlayerID, Snapshot)` — in dev this writes to a SaveGame; in production this is the one and only code path allowed to call the backend's stash-write endpoint, authenticated as the dedicated server (not the player).

**Preventing client self-award**: the client never calls anything named "AddItemToStash." The only server entrypoint into persistent storage is the extraction-processing function, and it only accepts data the server itself recorded during the raid (the live `FWSInventoryList` it was already replicating and validating all match). There is no RPC surface where a client provides the reward payload.

### 4.11 Persistent Stash & Base

- **Persistent stash**: `FWSItemInstance` array, same struct format as raid inventory (4.9), owned by Stash Subsystem.
- **Loadouts/presets**: named `FWSLoadoutPreset` structs (weapon+attachment+backpack+quickslot InstanceGUID references) stored per-character, validated against current stash contents at deployment time (a saved preset referencing an item you no longer own fails validation gracefully, doesn't crash deployment).
- **Currency/crafting resources**: simple integer/stack ledgers on the same subsystem, mutated only by server-validated functions (vendor purchase, extraction reward, crafting consume).
- **Character progression / base upgrades / vendors**: read-mostly Data Table/Data Asset definitions (vendor stock tables, base upgrade cost tables) combined with a small amount of per-player mutable state (unlocked tiers) in the Progression Subsystem.
- **Insurance**: explicit system (per 1.3) — an item flagged "insured" at deployment (cost deducted up front) is returned to stash on death via the same extraction-processing pathway, branching on death instead of success, still 100% server-computed.
- **Save versioning/migration**: every `SaveGame`/backend document includes a `SchemaVersion` int; load path runs sequential migration functions (`MigrateV1ToV2`, etc.) — never assume the save format is static across development.
- **Server-side validation**: every stash mutation (vendor buy/sell, extraction merge, crafting) is one funnel function per operation, same discipline as inventory transactions.
- **Local development fallback vs. future backend**: SaveGame-backed `StashSubsystem` implements an interface (`IWSPersistenceProvider`) with `LoadStash`, `SaveStash`, `MergeExtraction` — swapping to a backend-service-backed implementation later is an implementation swap behind the same interface, not a rewrite of every calling system. **Build this interface seam now — it's cheap today and expensive to retrofit later.**

### 4.12 Leveling & Progression

- **Account progression**: cross-character meta-XP (cosmetic unlocks, account-wide perks) — additive, never power-inflating in a way that breaks PvP fairness (per 1.1 design principle).
- **Character progression**: per-character level from XP, unlocking perk-slot count (not raw stat power) and QoL stats (stamina regen, revive speed, carry weight caps) — capped multipliers (e.g., max +15%) so a max-level character is meaningfully more comfortable to play, not unkillable to a new player.
- **Weapon proficiency**: per-weapon-archetype XP unlocking attachment access/cosmetics, not damage — keeps weapon balance server-tunable via Data Table without touching player-earned progress.
- **Skill unlocks / cosmetic progression / base progression**: all read from Progression Subsystem state, gated by Data-Table-defined thresholds.
- **Match XP vs extraction bonus vs death penalty**: XP awarded incrementally during the raid (kills, objectives) *and* a bonus multiplier only on successful extraction — death loses the extraction bonus but keeps incremental XP already banked (per 1.1's anti-rage-quit design decision), computed and applied server-side at match-end alongside reward calculation (4.10).
- **Balancing risk**: incremental-during-raid XP must be tuned low enough that "die on purpose after farming kills" isn't more efficient than extracting — a spreadsheet/data-table tuning problem, flag for playtesting, not a code problem.
- **Data storage/replication**: progression numbers replicate to the owning client only (`COND_OwnerOnly`) — other players don't need your XP breakdown, only your visible level/rank.
- **Preventing progression exploits**: identical discipline to inventory — one funnel function per XP-granting event, server-only, no client-reported XP amounts ever trusted.

### 4.13 AI & NPCs

**Comparison:**

| Approach | Dev Speed | Complexity | Debuggability | Scales to multi-archetype squads | Verdict |
|---|---|---|---|---|---|
| Behavior Tree only | Fast to start, familiar tooling | Moderate | Good (mature debugger) | Degrades — deep nested trees for many states | Acceptable fallback |
| State Tree only | Moderate ramp-up | Moderate | Good (newer debugger, improving each engine version) | Better — flatter state+transition model | **Recommended primary** |
| Utility AI (score-based action selection) | Slower to hand-roll (no first-class UE utility AI framework as of 5.4) | Higher (build your own scoring framework or use EQS scoring as a proxy) | Harder to reason about ("why did it pick that") | Best fit for nuanced squad tactics eventually | Defer — post-MVP enhancement layered *on top of* State Tree via EQS scoring, not a replacement |
| Hybrid: State Tree (state/flow) + EQS (spatial scoring) + Smart Objects (world interaction) | Moderate | Moderate-high, justified | Good | Best | **Recommended** |

- **Enemy archetypes**: Data-Asset-defined (`UWSAIArchetypeDefinition`: health, damage, perception radii, State Tree asset reference, loot table reference).
- **Perception**: `UAIPerceptionComponent` (sight + hearing), feeding State Tree state transitions (Patrol → Investigate → Combat → Search → Flee/Regroup).
- **Combat decisions**: State Tree tasks query EQS for cover/flank scoring, respect a `GroupCoordinator` (lightweight server-side object per AI squad) to avoid all-AI-flank-same-point behavior.
- **Navigation/Cover**: NavMesh + EQS cover-point generators tagged in level (or runtime cover-point generation if budget allows post-vertical-slice).
- **Patrols/Search/Investigation**: State Tree states, standard.
- **Group coordination/Threat evaluation**: `GroupCoordinator` tracks claimed cover/flank slots (Smart-Object-style claim/release) and aggregate threat score to decide push/retreat as a unit, not purely per-AI.
- **Ranged/Melee combat**: same weapon framework as players where sensible (AI "uses" a subset of `AWSWeapon` archetypes) for hitscan consistency; melee is a simple attack-ability + animation-driven hit window.
- **Traversal**: AI restricted to NavMesh-reachable traversal (mantle/vault via NavLink proxies) — **AI does not need grapple support in MVP** (brief says "if relevant" — it is not relevant for a first vertical slice; a grapple-capable AI archetype is a clean post-MVP addition since the underlying CMC custom mode already supports any pawn using that CMC subclass).
- **Loot guarding / extraction-zone behavior**: State Tree states referencing Smart Object "guard anchor" points; extraction-zone denial is a specific combat-priority weight, not a separate system.
- **Spawning/Despawning**: AI Spawn Director (4.10) pools/recycles AI Pawns, spawns out of player sightlines, despawns when far from all players and not in active combat.
- **Optimization**: perception tick intervals staggered per-AI (not all AI perceiving every frame), EQS query cooldown per-AI, State Tree evaluation frequency reduced for AI far from any player ("LOD" the AI think-rate, not just render-rate).
- **Network authority**: 100% server-side decision-making; clients only receive replicated Pawn transform/animation state + relevant Gameplay Tags, identical to how player characters replicate.

### 4.14 Animation Architecture

- **Main AnimBP**: locomotion state machine driven by movement-derived data (speed, acceleration, custom-mode-derived Gameplay Tags) + `Should Move In Editor`-style debug hooks.
- **Linked Animation Layers**: per-weapon-archetype overlay (rifle/pistol/melee/unarmed) layered on the shared locomotion base — switched by equipped-weapon-archetype tag, not by duplicating the whole AnimBP.
- **Weapon animation layers**: fire/reload/ADS montages + layer-specific additive aim offsets.
- **Additive aiming / upper-body overlays**: aim-offset blend space (yaw/pitch) additively layered over locomotion so aiming works mid-traversal without a full pose duplicate per direction.
- **Reload/traversal/grapple animations**: montages, root-motion-enabled where the CMC custom mode expects root motion (mantle/vault/climb start), Motion Warping notify for exact ledge alignment.
- **IK**: foot IK for uneven terrain, two-bone IK for weapon-hand/off-hand grip.
- **Motion Warping**: mantle/vault ledge alignment, revive-interaction alignment to the downed player.
- **Pose Search databases**: **not used in MVP** (that's the Motion Matching feature set, deferred per Step 2) — revisit only if you adopt Motion Matching later.
- **Gameplay Tags driving animation state**: single source of truth (`State.*`, `Weapon.State.*`, `Traversal.*` tags mirrored from CMC/ability state) queried by AnimBP instead of parallel bespoke enums duplicated between gameplay and animation code.
- **Network synchronization**: animation state is a *function of* already-replicated gameplay state (tags, movement mode, montage-position via standard `RepAnimMontage`), never separately replicated — this avoids a whole class of "animation looks different on each client" bugs caused by driving animation from client-local-only variables.
- **First/third-person considerations**: third-person-primary (per 4.2) simplifies this to "one skeleton, one animation set," which is a deliberate, load-bearing simplification for a solo dev.

### 4.15 UI Architecture

- **HUD** (Health/Stamina/Ammo/Interaction prompts/Compass): thin `UUserWidget`s bound to a `UWSHUDViewModel` (per-local-player `UObject`, not an actor) that listens to Gameplay Message Subsystem broadcasts (fired from `OnRep_` handlers on the real gameplay state) — widgets never hold a direct reference to the Character/Component, only to the ViewModel.
- **Inventory/Backpack/Stash**: CommonUI activatable widgets bound to the Inventory/Stash Subsystem's replicated `FWSInventoryList` via the same ViewModel pattern; drag-drop generates transfer-intent RPCs (4.9), never mutates local widget state as if it were truth.
- **Extraction timer / teammate state / downed-revive UI / loot notifications**: all driven by Gameplay Message broadcasts triggered from replicated state changes — this is precisely the decoupling the Gameplay Message Subsystem exists for (Step 2 table).
- **Progression/base/settings/key rebinding screens**: standard CommonUI screens reading Progression Subsystem / Local Player Subsystem (settings, rebinding) state.
- **Decoupling principle, stated once, applied everywhere**: **Gameplay state changes → `OnRep`/attribute-change delegate → Gameplay Message broadcast → ViewModel updates → Widget binds to ViewModel.** A widget is never destroyed by an actor going away (Character death, spectator transition) because it was never holding a pointer to that actor in the first place.

---

## STEP 5 — C++ / Blueprint Split

| System | C++ Responsibilities | Blueprint Responsibilities | Data Source | Replication Owner | Server Authority Rules | Designer-Facing Controls | Testing Method |
|---|---|---|---|---|---|---|---|
| GameMode/Match Flow | Phase state machine, spawn selection, validation gateway | — (BP GameMode child only for map-specific spawn point tagging config) | `UWSMatchConfig` Data Asset | GameState (phase enum) | 100% server | Match config asset (timers, phase durations) | Automation test: simulate phase transitions headless |
| Character Movement/Traversal | CMC subclass, custom modes, TraversalComponent traces | Anim montage authoring, Motion Warping notify placement | Traversal tuning Data Asset (speeds, angles) | Standard CMC replication | Server-simulated, client-predicted | Speed/angle thresholds in Data Asset | PIE 2-client test, high-latency emulation |
| Weapon Firing | Weapon base/archetypes, damage/lag-comp, Ability C++ base | Weapon child BP (mesh/FX/sound references only), Anim montages | `UWSWeaponDefinition` PDA | Server confirms hit/damage; client predicts cosmetics | Server validates every shot | Weapon stat PDA fields | Automation test: simulated fire-rate/spread; 2-client hit-reg test |
| Health/Stamina | AttributeSets, GameplayEffects, HealthComponent/StaminaComponent facades | UI-facing widget bindings only | GE Blueprint assets (designer-tunable magnitudes) | ASC on PlayerState | Server-only modification | GE magnitude/curve tables | Automation test: damage/heal math; multi-client downed/revive test |
| Grapple | GrappleComponent, CMC custom mode, GA_Grapple | Cable/Niagara visual BP, montage | Grapple tuning Data Asset | CMC replication | Server validates attach point | Pull speed/cooldown/stamina cost fields | 2-client desync test under 150ms+ latency emulation |
| Inventory/Backpack | Transaction functions, FFastArraySerializer container, Item Instance/Definition types | Widget layout (drag-drop visuals) | Item/Backpack PDAs, Loot Data Tables | Container owner (server) | Every mutation server-validated | Item stats, backpack capacity | Automation test: transaction edge cases (over-capacity, concurrent transfer); dupe-attempt scripted test |
| Extraction Manager | Phase logic, snapshot/reward calc, persistence funnel call | Zone volume BP (visual/audio only) | `UWSMatchConfig`, loot tables | GameState (zone status) | Server-only reward calc | Zone placement, countdown duration | Functional test: simulate extraction with fabricated client RPCs attempting self-award (must fail) |
| Stash/Progression | Subsystem classes, `IWSPersistenceProvider`, funnel functions | Vendor/base UI screens | Progression/vendor Data Tables | Subsystem (server-authoritative in prod) | Every write server-validated | XP curves, vendor stock, upgrade costs | Automation test: save/load roundtrip + schema migration; exploit-attempt test (direct client RPC to write stash → must not exist) |
| AI | AI Controller, State Tree tasks/evaluators (C++ where perf-sensitive), Perception config | State Tree asset graph authoring, EQS query BP graphs | AI Archetype PDA | Server-only | Full server authority | Archetype PDA stats, State Tree graph, EQS queries | Automation test: perception detection ranges; stress test with N AI actors for tick budget |
| Animation | AnimBP C++ base class (thin, exposes tag-driven getters) | Full AnimBP graphs, Linked Layers, montages | Gameplay Tags mirrored from state | N/A (derived, not separately replicated) | N/A | Everything animation-visual | Visual QA pass, not automatable meaningfully |
| UI | ViewModel `UObject`s, Gameplay Message payload structs | All widget layout/styling/CommonUI screens | ViewModel-projected state | N/A (client-local) | N/A (read-only projection) | Widget layout, styling | Manual QA; automation test for ViewModel-updates-on-message-broadcast |

**Where Blueprint is the better tool:** animation graph authoring (there is no serious C++ alternative to the AnimBP graph tool), VFX/audio notify wiring, widget layout/styling, weapon *content* children (mesh/sound/FX references over a C++ stat base), level-specific dressing.
**Where C++ gives a measurable advantage:** anything server-authoritative (full stop — Blueprint-only server logic is both slower to execute at scale and, more importantly, harder to audit for the exact security boundary this design depends on), replication-heavy data structures (`FFastArraySerializer` requires C++), performance-sensitive AI/perception evaluation at higher actor counts, and anything you want covered by C++ Automation Tests (Blueprint functional tests exist but C++ unit tests are faster to run in CI).

---

## STEP 6 — Class Architecture

Pseudocode/signatures only, per instructions — full implementations exist only for the foundation classes actually scaffolded tonight (see repo `Source/WeightShooter/`).

### AWSGameMode (parent: `AGameModeBase`)
- Purpose: server-only match rule authority.
- Vars: `UPROPERTY() TObjectPtr<UWSMatchConfig> MatchConfig;` `EWSMatchPhase CurrentPhase;`
- Functions: `void StartMatch(); void AdvancePhase(EWSMatchPhase NewPhase); AActor* ChooseSpawnPoint(AController* Player); virtual void PostLogin(APlayerController* NewPlayer) override;`
- No replicated properties (GameMode doesn't exist client-side). No RPCs.
- BP exposure: map-specific child BP only for spawn-point-tag config.
- Lifetime: server-only, one per match.

### AWSGameState (parent: `AGameStateBase`)
- Vars: `UPROPERTY(ReplicatedUsing=OnRep_MatchPhase) EWSMatchPhase MatchPhase;` `UPROPERTY(Replicated) float ExtractionCountdown;` `UPROPERTY(Replicated) TArray<FWSExtractionZoneState> ZoneStates;`
- Functions: `void OnRep_MatchPhase();`
- Replicates to all. No RPCs (state, not events).

### AWSPlayerController (parent: `APlayerController`)
- Vars: input mapping context stack (client-only, not replicated).
- Functions: `void Server_RequestDeploy(FWSLoadoutPresetHandle Preset);` (reliable server RPC, validated against Stash Subsystem before travel)
- Owns: camera management, HUD widget creation.

### AWSPlayerState (parent: `APlayerState`)
- Vars: `UPROPERTY(VisibleAnywhere) TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;` `UPROPERTY(Replicated) FWSAccountProgressionSummary ProgressionSummary;`
- Implements `IAbilitySystemInterface`.
- Survives character death/respawn — this is where ASC lives (standard GAS MP pattern).

### AWSCharacter (parent: `ACharacter`)
- Components: `UWSHealthComponent* HealthComponent; UWSStaminaComponent* StaminaComponent; UWSCombatComponent* CombatComponent; UWSInventoryComponent* InventoryComponent; UWSEquipmentComponent* EquipmentComponent; UWSInteractionComponent* InteractionComponent; UWSTraversalComponent* TraversalComponent; UWSGrappleComponent* GrappleComponent;`
- Movement component override: `UWSCharacterMovementComponent` (set via `ACharacter(const FObjectInitializer&)` constructor override of `CharacterMovementComponentName`).
- Interfaces: `IAbilitySystemInterface` (forwards to PlayerState's ASC).
- Functions: `virtual void PossessedBy(AController*) override;` (init ASC actor info), `virtual void OnRep_PlayerState() override;` (init ASC actor info on client).
- Tags: reads `State.*` from ASC's loose/granted tags.
- No persistent data — this class dies every downed→dead transition.

### UWSCharacterMovementComponent (parent: `UCharacterMovementComponent`)
- Custom modes: `CMOVE_Mantle, CMOVE_Vault, CMOVE_Climb, CMOVE_Grapple, CMOVE_Slide` (byte enum via `Custom Movement Mode`).
- Functions: `virtual void PhysCustom(float DeltaTime, int32 Iterations) override;` dispatches to `PhysMantle/PhysVault/PhysClimb/PhysGrapple/PhysSlide`.
- Talks to `UWSTraversalComponent`/`UWSGrappleComponent` for warp targets/attach points, but owns the actual velocity/position integration.

### UWSHealthComponent (parent: `UActorComponent`) + UWSHealthSet (parent: `UAttributeSet`)
- HealthSet Attributes: `Health, MaxHealth, IncomingDamage (meta)`.
- Component functions: `bool IsDowned() const; bool IsDead() const; void Server_ApplyDamage(...);` (delegates to GE application against owner's ASC)
- RPCs: none directly — GAS's replication handles attribute sync; component exposes delegates (`OnHealthChanged`, `OnDowned`, `OnDied`) for gameplay/UI to bind.

### UWSStaminaComponent (parent: `UActorComponent`) + UWSStaminaSet (parent: `UAttributeSet`)
- StaminaSet Attributes: `Stamina, MaxStamina, RegenRate.`
- Component functions: `bool CanAffordCost(float Cost) const;`

### UWSCombatComponent (parent: `UActorComponent`)
- Holds currently-equipped weapon reference, grants/removes weapon Abilities on equip/unequip.
- Functions: `void EquipWeapon(FWSItemInstance WeaponInstance); void Server_Fire(); `(routed to the ability system in practice — listed here for boundary clarity)

### UWSWeaponComponent (parent: `UActorComponent`, lives on the `AWSWeapon` actor, not the Character)
- Purpose: shared firing-method-agnostic bookkeeping (ammo count read/write against the owning item instance, fire-rate gating) used by both Hitscan/Projectile subclasses' Abilities.

### UWSInventoryComponent (parent: `UActorComponent`)
- Vars: `UPROPERTY(Replicated) FWSInventoryList Items;` (FFastArraySerializer wrapper)
- Functions: `bool Server_TryAddItem(...); bool Server_TryRemoveItem(...);` (called only by the transaction funnel functions, never directly by UI)

### UWSEquipmentComponent (parent: `UActorComponent`)
- Vars: fixed-slot references (primary/secondary/melee/backpack/quickslots) as `FWSItemInstance` handles.

### UWSInteractionComponent (parent: `UActorComponent`)
- Functions: `void TraceForInteractable(); void Server_Interact(AActor* Target);`
- Interfaces used: `IWSInteractable` implemented by loot containers, downed players, vendors, extraction volumes.

### UWSTraversalComponent (parent: `UActorComponent`)
- Functions: `bool DetectMantle(FWSTraversalHitResult& Out) const; bool DetectVault(...) const; bool DetectClimbStart(...) const;`
- Feeds `UWSCharacterMovementComponent`.

### UWSGrappleComponent (parent: `UActorComponent`)
- Functions: `bool TraceForGrapplePoint(FVector& OutPoint) const; void Server_RequestAttach(FVector Point);`
- Feeds `CMOVE_Grapple`.

### AWSExtractionManager (parent: `AInfo`, server-spawned by GameMode)
- Functions: `void RegisterZone(AWSExtractionZone*); void Server_ExtractPlayer(APlayerState*);`
- The sole entrypoint from raid → persistence.

### AWSLootContainer (parent: `AActor`)
- Implements `IWSInteractable, IWSLootable`.
- Vars: `UPROPERTY(Replicated) FWSInventoryList Items;`
- Dormancy after initial replication burst.

### UWSItemDefinition (parent: `UPrimaryDataAsset`)
- Vars: `FName ItemID; FText DisplayName; float Weight; int32 MaxStackSize; TSoftObjectPtr<UTexture2D> Icon;`

### FWSItemInstance (struct, `FFastArraySerializerItem`)
- Vars: `FName ItemDefinitionID; FGuid InstanceGUID; int32 Quantity; FWSItemMutableState MutableState;` (durability/ammo/attachments — small inline struct, not a UObject, to keep replication cheap)

### UWSWeaponDefinition (parent: `UPrimaryDataAsset`, extends/references `UWSItemDefinition` fields conceptually via composition)
- Vars: `float BaseDamage; float FireRate; FRuntimeFloatCurve SpreadCurve; FRuntimeFloatCurve RecoilCurve; int32 MagazineSize; TSubclassOf<AWSWeapon> WeaponClass;`

### UWSBackpackDefinition (parent: `UPrimaryDataAsset`)
- Vars: `float WeightCapacity; int32 QuickSlotCount;`

### AWSAICharacter (parent: `AWSCharacter` or a sibling `ACharacter`-derived base sharing components — recommendation: sibling base sharing Health/Stamina/Combat components via composition, not inheriting the full player Character to avoid dragging in player-only components like Inventory's UI-facing surface)
### AWSAIController (parent: `AAIController`)
- Vars: `UPROPERTY() UStateTreeComponent* StateTreeComponent;`
- Functions: `virtual void OnPossess(APawn*) override;`

### UWSSaveProfile (parent: `USaveGame`, **dev/offline only**)
- Vars: `int32 SchemaVersion; FWSInventoryList StashItems; FWSAccountProgressionSummary Progression;`

### UWSStashSubsystem (parent: `UGameInstanceSubsystem`, implements `IWSPersistenceProvider`)
- Functions: `void LoadStash(); void SaveStash(); bool Server_MergeExtraction(FWSInventoryList Snapshot);`

### UWSProgressionSubsystem (parent: `UGameInstanceSubsystem`)
- Functions: `void Server_GrantXP(APlayerState*, float Amount, FGameplayTag Source);`

---

## STEP 7 — Data Architecture

| Data Type | Representation | Why |
|---|---|---|
| Gameplay Tags | Native Gameplay Tag hierarchy (`Config/DefaultGameplayTags.ini` or a `UGameplayTagsManager` native table) | Needs engine-wide replication-friendly identity, not a custom enum |
| Item Definitions | Primary Data Asset | Per-item behavior hooks possible later (e.g., BP-overridable `OnConsume`), Asset-Manager-registered |
| Weapon Definitions | Primary Data Asset | Same reasoning; large per-weapon field set benefits from asset editor over spreadsheet rows |
| Weapon Instances | Struct (`FWSItemInstance` + weapon-specific `FWSWeaponMutableState`) | Runtime-mutable, replicated, must be cheap and copyable |
| Backpack Definitions | Primary Data Asset | Same as Item/Weapon |
| Damage Definitions | Gameplay Effect assets + Data Table for type-multiplier lookups | GE for the modification logic, Data Table for the flat multiplier matrix (spreadsheet-shaped data) |
| AI Archetypes | Primary Data Asset (references a State Tree asset + stat fields) | Needs an asset reference field (State Tree), not flat-row-friendly |
| Traversal Settings | Data Asset (one shared tuning asset, not per-character) | Global tuning values, no per-row structure needed |
| Grapple Settings | Data Asset | Same reasoning |
| Progression Tables (XP curves) | Curve Table | Exactly what Curve Tables are for |
| Loot Tables | Data Table | Flat, spreadsheet-shaped, CSV-importable, frequently re-tuned by a designer |
| Extraction Zones | Level-placed Actor instances + a small config struct per instance, not a global table | Position/geometry is level data, not abstract data |
| Leveling Curves | Curve Table | Same as progression XP curves |
| Base Upgrades | Data Table | Flat cost/unlock rows |
| Runtime mutable state (ammo, durability, stack quantity, current HP) | **Never** in the Data Asset/Data Table — always in an instance struct or replicated component property | Static definitions must stay static across all players/instances; violating this corrupts shared data |

---

## STEP 8 — Folder & Module Structure

```
WeightShooter/
  WeightShooter.uproject
  Config/
    DefaultEngine.ini
    DefaultGame.ini
    DefaultInput.ini
    DefaultGameplayTags.ini
  Source/
    WeightShooter.Target.cs
    WeightShooterEditor.Target.cs
    WeightShooter/                      # primary runtime module
      WeightShooter.Build.cs
      Public/
        WeightShooter.h
        Core/            # GameMode, GameState, PlayerController, PlayerState, MatchConfig
        Character/        # WSCharacter, movement component
          Components/      # Health, Stamina, Combat, Inventory, Equipment, Interaction, Traversal, Grapple
        Weapons/          # WSWeapon + archetypes, WeaponDefinition
        Abilities/        # GAS AttributeSets, GameplayAbility subclasses, GameplayEffect C++ bases
        Inventory/        # Item Definition/Instance, FastArraySerializer container
        Extraction/       # ExtractionManager, ExtractionZone, LootContainer
        AI/               # AIController, AI archetype Data Asset, GroupCoordinator
        Persistence/       # SaveProfile, StashSubsystem, ProgressionSubsystem, IWSPersistenceProvider
        UI/               # ViewModels, Gameplay Message payload structs
      Private/
        (mirrors Public/ folder structure 1:1)
    WeightShooterEditor/    # Editor-only module (custom asset editor utilities, validation commandlets) — created when needed, not day one
  Plugins/
    (third-party/engine plugins only if truly needed — avoid a Plugins-per-feature habit; this project's own systems live in Source/WeightShooter, not as internal plugins, since there is no reuse-across-projects need yet)
  Content/
    Characters/
      Player/
      AI/
    Weapons/
      _Shared/
      Rifle/  Pistol/  Shotgun/  Special/
    Animation/
      Player/  AI/  Shared/
    Abilities/
      Attributes/  Abilities/  Effects/
    Inventory/
      Items/  Backpacks/  Icons/
    Extraction/
      Zones/  LootTables/
    AI/
      Archetypes/  StateTrees/  EQS/
    UI/
      HUD/  Inventory/  Stash/  Menus/
    Audio/
    Maps/
      Hub/  Raid_Prototype/  DevTest/
    DeveloperAssets/       # scratch/test-only assets, never referenced by shipping content
    Tests/                 # functional/automation test maps and blueprints
```

**Naming conventions:** `A`-prefix Actors, `U`-prefix Components/Subsystems/Objects, `F`-prefix structs, `E`-prefix enums, project-code prefix `WS` before the descriptive name (`AWSCharacter`, not `ACharacter2`). Content assets: `BP_`, `WBP_` (widgets), `DA_` (Data Assets), `DT_` (Data Tables), `GE_`/`GA_` (Gameplay Effects/Abilities), `AS_` (Attribute Sets — Blueprint-exposed helper assets if any), `ST_` (State Trees), `AM_` (Anim Montages), `ABP_` (Anim Blueprints).
**Dependency rule:** `Content/` assets may reference `Source/` C++ classes; `Source/` C++ must never soft/hard-reference specific `Content/` assets by path (route through Data Assets/Asset Manager IDs instead) — this is what keeps content iteration from requiring a recompile.

---

## STEP 9 — Dependency Order

```
FOUNDATION (must exist before anything else)
  Project scaffold (.uproject, modules, Target.cs)
  → GameMode / GameState / PlayerController / PlayerState skeleton
  → WSCharacter + WSCharacterMovementComponent skeleton (no traversal yet, just replicated movement working, 2-client tested)
  → GAS wiring: ASC on PlayerState, HealthSet + StaminaSet, basic damage/heal test abilities

PARALLELIZABLE AFTER FOUNDATION (no dependency on each other, both depend on Foundation)
  ├─ Weapon framework (Hitscan archetype + one weapon definition + fire/reload Abilities)
  └─ Traversal framework (sprint/slide/mantle/vault custom CMC modes)

BLOCKED UNTIL THE ABOVE TWO EXIST
  Grapple (needs CMC custom-mode pattern proven by Traversal work; needs Ability pattern proven by Weapons work)
  Downed/Revive (needs Health/Combat both functioning — a player must be able to take damage from a real weapon first)

PARALLELIZABLE ONCE GRAPPLE + DOWNED/REVIVE EXIST
  ├─ Inventory/Backpack/Equipment (depends on Item Definition/Instance types existing, not on Grapple/Downed directly — could actually start earlier in parallel with Traversal if bandwidth allows; listed here because solo dev bandwidth, not a hard technical dependency)
  └─ AI combat (State Tree + EQS) — depends on Weapon framework (AI needs something to shoot with) and Traversal (AI needs NavMesh-compatible movement, simpler subset)

BLOCKED UNTIL INVENTORY EXISTS
  Extraction Match System (needs a real inventory to snapshot/transfer)
  Persistent Stash (needs the same FWSItemInstance format to receive extracted snapshots)

BLOCKED UNTIL EXTRACTION + STASH EXIST
  Progression/Leveling (rewards need somewhere authoritative to land)

DELAYED UNTIL SYSTEMS ABOVE ARE STABLE (per instructions: no polish before systems)
  Full Animation polish (Linked Layers beyond placeholder, Motion Warping tuning)
  Full UI polish (CommonUI screens beyond functional placeholders)
  Large content production (additional maps, full weapon roster, full AI archetype roster)

HIGHEST TECHNICAL RISK (flag now, revisit at every checkpoint)
  Grapple networking (custom CMC mode correctness under latency)
  Inventory transaction correctness (dupe prevention)
  Lag-compensated hit registration
  AI perf at target actor counts

LIKELY TO NEED A THROWAWAY PROTOTYPE BEFORE THE "REAL" IMPLEMENTATION
  Grapple feel (prototype the swing/pull physics numbers in a blank test map before wiring it into the full Ability/Component/CMC hybrid)
  Backpack UI drag-drop interaction feel (prototype with dummy data before wiring real transactions)
```

---

## STEP 11 — Vertical Slice Definition

**Include:**
- One playable raid map (small, dense enough to test all systems without large-content cost) + one instanced hub map.
- One deployment flow: hub → loadout select → server-validated deploy → travel.
- One player character (full component set).
- 3 weapons: one hitscan rifle, one hitscan pistol/sidearm, one shotgun (validates archetype-subclass approach with more than one type).
- One backpack tier (proves the slot+weight model; a second tier is pure data, not needed to prove the system).
- Loot: containers + player-remains looting, one loot table.
- 2–3 AI archetypes (a ranged patrol archetype, a melee rusher archetype — proves State Tree + EQS generalizes across behavior, not just one).
- Health/damage/downed/revive/self-revive (at least the mechanic, even if unbalanced).
- Traversal: sprint, slide, mantle, vault (climb can wait — it's the least differentiating of the set for a first slice).
- Grapple: functional pull-to-point at minimum; swing physics can be a stretch goal within the slice.
- One extraction zone with countdown + contest.
- Match completion (success + failure paths both functional).
- Persistent stash transfer (extraction → stash merge, SaveGame-backed).
- Basic progression: one XP curve, one visible level number, no perk tree yet (that's polish-stage content).
- Functional multiplayer UI: HUD (health/stamina/ammo/interaction/extraction timer/downed-revive prompts), minimal inventory/stash screen (function over styling).

**Deliberately excluded from the vertical slice:** climbing (traversal subset is enough to prove the CMC pattern), shields/limb damage/armor depth, multiple backpack tiers, crafting, vendors beyond a stub, base upgrades beyond a stub, cosmetic progression, shared/social hub, join-in-progress, dynamic scripted events, full weapon roster/attachment depth, Motion Matching, Replication Graph, backend service (SaveGame is acceptable through vertical slice — see Step 16 for exactly when to replace it).

---

## STEP 12 — Testing Strategy

| Category | What to test | Tooling |
|---|---|---|
| Unit tests | Damage math, XP curve evaluation, inventory capacity checks, item instance move-not-copy logic | UE Automation Framework (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`) |
| Functional tests | Extraction phase transitions, revive interrupt logic, spawn selection fairness | Functional Test actors in a dedicated `Tests` map |
| Automation (editor-driven) | Full replication smoke test (2 PIE clients, headless) | Gauntlet or PIE automation |
| Network emulation | Packet loss (5–10%), latency (100–250ms), jitter | Built-in `Net PktLag`/`Net PktLoss` console commands during PIE/dedicated server testing |
| Listen-server testing | Local iteration only — sanity, not final validation | Manual, daily |
| Dedicated-server testing | Final validation for every networked feature before calling it "network tested" | Local `-server`/`-game` split process minimum weekly, cloud/dedicated hosting once Milestone 7+ |
| Multiple clients | Minimum 2 for MVP validation, 4–6 for squad-size validation before vertical slice sign-off | PIE multi-client or multiple standalone instances |
| Join-in-progress | Explicitly **not supported for raids** in MVP — test that the deployment flow correctly *rejects* a mid-raid join attempt rather than crashing | Functional test |
| Disconnects | Kill a client process mid-raid, verify grace-window/abandon logic | Manual + scripted (kill process via test harness) |
| Inventory duplication | Scripted client sending rapid duplicate transfer RPCs with the same instance GUID; must resolve to exactly one successful transfer | Automation test simulating malformed/replayed RPCs |
| Extraction exploits | Scripted client attempting to call extraction-reward path with a fabricated inventory payload; must fail (no such RPC surface should even exist — this test asserts the API surface, not just behavior) | Code review + automation test asserting the funnel function signature takes no client-supplied item data |
| Revive exploits | Two clients rapid-toggling revive interaction to see if state is double-applied | Automation/manual repro test |
| Movement exploits | Speed-hack test (modify client-side speed value, verify server rejects/corrects via CMC's built-in server move validation) | Manual with a debug console override |
| Grapple desync | 200ms+ latency emulation while grappling, verify server reconciliation converges (no permanent position drift) | Manual with `Net PktLag` |
| Save corruption | Truncate/corrupt a SaveGame file, verify graceful fallback/error instead of crash | Manual file-corruption test |
| Persistence rollback | Simulate a failed backend write (dev: simulate `MergeExtraction` returning failure), verify raid inventory isn't silently lost | Automation test with a fault-injected persistence provider |
| AI performance | Profile with 20/40/80 concurrent AI actors, record frame time delta | Unreal Insights |
| Large actor counts | Loot container + AI actor count stress test on a dedicated server, measure bandwidth/CPU | Unreal Insights + `stat net` |

**Pass/fail criteria for the most important systems:**
- Inventory transactions: **zero** successful duplication across 1,000 scripted rapid-transfer attempts = pass.
- Extraction reward path: **zero** code paths where a client-supplied value reaches the persistence write = pass (structural/code-review criterion, not just runtime).
- Hit registration under 150ms latency: server-authoritative hit results match what a human observer would call a "fair hit" in manual playtest = pass (this one is necessarily partly subjective — document the playtest protocol).
- Grapple under 200ms+jitter: character converges to server position within 0.5s of detach, no visible rubber-banding during the grapple itself = pass.

---

## STEP 13 — Performance Plan

| Area | Likely Bottleneck | When to Optimize | Metric to Collect First |
|---|---|---|---|
| AI | Perception tick cost, State Tree evaluation frequency at high actor count | When AI count in vertical slice testing exceeds ~30 concurrent | `stat AI`, Unreal Insights AI trace |
| Animation | Anim Blueprint evaluation cost per-character at distance | Post-vertical-slice, if frame time regresses with squad-size AI+player counts | `stat anim`, Insights animation trace |
| Motion Matching | N/A — deferred feature | N/A | N/A |
| Replication | Bandwidth from loot/AI actor churn | When default replication shows saturating bandwidth in `stat net` during stress test | `stat net`, per-actor bandwidth breakdown |
| Weapon effects | Niagara muzzle/impact FX pool exhaustion at high fire-rate/AI-count | If VFX frame cost spikes during combat-heavy stress test | Niagara profiler |
| Inventory replication | `FFastArraySerializer` delta size if items mutate very frequently (shouldn't, if durability/ammo changes are batched not per-tick) | Only if profiling shows it, not preemptively | `stat net` per-component breakdown |
| Loot actors | Actor count/dormancy correctness | If loot-heavy areas show relevancy cost | `stat net`, actor count debug |
| UI bindings | ViewModel broadcast fan-out cost if many widgets bind to one message | Unlikely at this scale; check only if HUD updates show frame hitches | Insights UI trace |
| Niagara | Particle count under heavy combat | Combat stress test | Niagara profiler |
| Audio | Concurrent sound instance limits during large firefights | Combat stress test | Audio profiler/concurrency debug |
| Physics | Ragdoll/lootable-remains physics cost at high death count | Extended-session stress test | `stat physics` |
| Grappling | CMC custom mode tick cost (should be negligible — it's just more velocity integration) | Unlikely to bottleneck; verify once, don't preemptively optimize | Insights, targeted |
| World Partition | Only relevant if the raid map grows beyond a single persistent level's comfortable size | When map production scope grows past vertical slice | Streaming profiler once adopted |
| Navigation | NavMesh rebuild cost if using dynamic/destructible geometry | If a destructible-environment feature is added post-MVP | Nav debug draw + rebuild timing |
| Save serialization | Large stash payload serialize/deserialize time | If stash item counts grow large in long-term playtesting | Simple stopwatch timing around load/save calls |

**When to optimize, stated plainly:** only after you have a metric showing a real cost, collected from the scenario you actually ship (vertical-slice-scale actor/player counts), never from guesswork. Every row above names the metric to collect *before* touching code — this list is a profiling checklist, not a to-do list of premature changes.

---

## STEP 14 — Risk Register

| Risk | Probability | Impact | Warning Signs | Mitigation | Fallback |
|---|---|---|---|---|---|
| Overly complex traversal | Medium | Medium | Mantle/vault detection feels unreliable across test geometry, frequent special-casing per-level | Build the tuning Data Asset early, test against a dedicated traversal test map, resist adding traversal types beyond the vertical-slice list | Cut climb/advanced traversal from MVP, ship sprint/slide/mantle/vault only |
| Grapple networking | Medium-High | High | Visible rubber-banding, desync reports under latency emulation | Prototype physics in an isolated test map before wiring into CMC; test at 150–250ms latency weekly once implemented | Reduce grapple to server-authoritative "snap to point" teleport-style traversal (less satisfying, but zero desync risk) if the custom CMC mode proves unworkable in your timeframe |
| Inventory duplication | Medium | Very High (kills economy trust) | Any transaction path that doesn't funnel through one validated function | Code review checklist enforcing the funnel-function rule; scripted dupe-attempt automation test in CI | Freeze new inventory features, audit every transaction call site against the single-funnel rule |
| Persistence (save corruption/rollback) | Medium | High | Load failures, silently lost items after extraction | Schema versioning from day one, fault-injection testing on the persistence provider interface | Keep a rolling backup of the last N valid stash saves during dev; in prod, backend transaction rollback |
| AI scale | Medium | Medium | Frame time regression as AI count grows in stress tests | Stagger perception/State Tree tick rates, pool AI actors, LOD think-rate by distance | Cap concurrent AI count harder than originally planned for vertical slice |
| Animation complexity | Medium | Medium | AnimBP graph sprawl, Linked Layer proliferation without a clear pattern | Enforce one Linked Layer per weapon archetype, not per weapon | Reduce weapon archetype count for vertical slice |
| Weapon architecture | Low (mitigated by hybrid design above) | Medium | New weapon type requires touching core firing code instead of just new data/subclass | Stick to the archetype-subclass + data-asset hybrid, resist "just one more special case" in the base class | Add a new archetype subclass rather than branching the base |
| GAS misuse | Medium | Medium | Abilities wrapping trivial non-networked interactions, or conversely damage bypassing GE application | Enforce the rule from Step 2: GAS for prediction/cooldown/tag/attribute needs only | Strip GAS usage back to Health/Stamina/Weapon/Status-effects only if scope creeps into wrapping everything |
| Blueprint bloat | Medium-High (classic solo-dev failure mode) | Medium | Any BP graph exceeding roughly one screen of nodes handling gameplay logic (not layout/FX) | Enforce the C++/BP split table (Step 5) as a literal checklist at each code review pass | Refactor offending BP logic into a C++ function during the next checkpoint, don't let it compound |
| Scope creep | High (extremely common in this genre's fan/solo projects) | Very High | Adding systems not in the vertical slice list (shared hub, crafting depth, cosmetic economy) before Milestone 13 | Hold the vertical slice list (Step 11) as a hard boundary; anything not listed is explicitly deferred, written down, not "just quickly added" | Cut the new addition, log it in a deferred-features list, revisit post-vertical-slice |
| Art production workload | High for a solo dev | High | Character/weapon/environment art becoming the long pole after systems are functional | Use greybox/placeholder art (Quixel/Marketplace packs) through the entire systems-development phase (Milestones 1–10); budget art production as its own explicit post-systems phase | Reduce vertical slice visual ambition before reducing systems scope — systems are the hard, novel part; a smaller-scoped art pass is a legitimate, common trade |
| Dedicated-server costs | Low pre-launch, Medium at launch | Medium | Underestimating monthly hosting cost when planning a public playtest | Budget cloud dedicated server costs (e.g., a few concurrent sessions on a small cloud VM tier) before committing to a public playtest date; EOS handles session/matchmaking for free, but you still pay for server compute | Limit public playtests to scheduled windows with a small number of concurrent sessions rather than an always-on public server |

---

## STEP 15 — Architecture Diagrams

**Overall game architecture**
```
 [Client A] [Client B] [Client C] ... 
      \        |        /
       \       |       /
        v      v      v
     +-------------------------+
     |   Dedicated Server      |
     |  GameMode / GameState   |
     |  ExtractionManager      |
     |  AI Directors           |
     +-----------+-------------+
                 |
                 v
     +-------------------------+
     |  Persistence Layer      |
     |  (SaveGame -> Backend)  |
     |  Stash / Progression    |
     +-------------------------+
                 ^
                 | (validated writes only, server-initiated)
     +-------------------------+
     |  Hub (per-client        |
     |  instanced, no combat)  |
     +-------------------------+
```

**Player class & component ownership**
```
 PlayerController (client input, camera)
        |
        v
 PlayerState (persists across pawn) ---- AbilitySystemComponent
        |                                      |
        v                                      v
 WSCharacter (per-life) <--- possesses ---  HealthSet / StaminaSet (Attributes)
   |-- WSCharacterMovementComponent (custom modes: mantle/vault/climb/grapple/slide)
   |-- HealthComponent (facade)      |-- StaminaComponent (facade)
   |-- CombatComponent               |-- InventoryComponent (FFastArraySerializer)
   |-- EquipmentComponent            |-- InteractionComponent
   |-- TraversalComponent            |-- GrappleComponent
```

**Weapon firing flow**
```
Client: Input -> GA_FireWeapon activates (predicted) -> local cosmetic FX/anim immediately
   |
   v (Server RPC via ability's networked activation)
Server: validate cooldown/ammo/tag state -> perform lag-compensated trace/projectile sim
   |
   v
Server: GameplayEffect(Damage) applied to target's HealthSet -> Health replicates down
   |
   v
All Clients: OnRep_Health -> Gameplay Message -> HUD/ViewModel updates; Multicast cosmetic impact FX
```

**Damage & revive flow**
```
Damage Instigator -> Server_ApplyDamage -> GE(Damage) -> Target HealthSet.Health -= amount
   |
   v
Health <= 0 ? -> GE grants State.Downed tag -> bleed-out FTimerHandle starts (server)
   |                                                  |
   |                                                  v (timer expires, no revive)
   |                                          State.Dead -> spawn LootableRemains -> Spectator
   v (teammate interacts before timer expires)
GA_Revive (channeled, server) -- WaitGameplayEvent(damage taken) cancels early
   |
   v (completes)
Remove State.Downed -> restore partial Health -> resume play
```

**Traversal flow**
```
TraversalComponent traces (forward + downward) each tick while grounded
   |
   v
Detect mantle/vault/climb eligibility -> compute Motion Warping target
   |
   v
Request CMC custom mode (Mantle/Vault/Climb) -> PhysCustom dispatch -> root-motion montage plays with warp target
   |
   v
Montage/mode completion -> CMC returns to Walking/Falling
```

**Grapple flow**
```
GA_Grapple activates (client predicted) -> GrappleComponent traces for valid surface
   |
   v (Server_RequestAttach with target point)
Server validates line-of-sight/distance/surface tag -> confirms attach point
   |
   v
CMC enters CMOVE_Grapple -> PhysGrapple integrates pull/swing velocity each tick (predicted + reconciled, same as normal movement)
   |
   v
Detach (input or reach point) -> CMC returns to Falling -> normal landing/fall-damage handling
```

**Inventory & item flow**
```
UI drag-drop (client) -> generates transfer INTENT only
   |
   v
Server_RequestTransferItem(Source, Dest, InstanceGUID, Qty)
   |
   v
Server: validate range/ownership/capacity -> atomic remove(Source) + add(Dest) -> or fail, nothing moves
   |
   v
FFastArraySerializer delta replicates to both containers' relevant observers -> ViewModel updates -> widget reflects real state
```

**Extraction flow**
```
Player enters ExtractionZone volume (server-tracked occupancy)
   |
   v
Server starts countdown (GameState-replicated) -- combat re-entry resets/contests it
   |
   v (countdown completes)
ExtractionManager::Server_ExtractPlayer -> snapshot current FWSInventoryList
   |
   v
Remove pawn from match -> queue snapshot for persistence merge (server-only call)
   |
   v
Player -> Debrief / Hub
```

**Match-to-stash persistence**
```
ExtractionManager (server) --snapshot--> IWSPersistenceProvider::Server_MergeExtraction
   |
   +--(dev)--> SaveGame write (local)
   |
   +--(prod)--> Dedicated server authenticates to Backend Service -> DB transaction -> ack
   |
   v
StashSubsystem updated -> next hub session reflects merged items
```

**AI decision flow**
```
AIPerceptionComponent (sight/hearing) -> updates blackboard-equivalent State Tree context
   |
   v
State Tree evaluates: Patrol -> Investigate -> Combat -> Search/Flee
   |         (Combat state queries EQS for cover/flank score, GroupCoordinator for claimed slots)
   v
Selected action -> Ability/movement request -> CMC/Combat systems (same pipeline as players)
   |
   v
Replicated Pawn transform/animation tags -> clients render, no client-side AI decision-making ever occurs
```

**Animation flow**
```
Gameplay state (Tags, CMC custom mode, ASC attributes) -- single source of truth --
   |
   v
AnimBP reads state each tick (no separate replicated animation state)
   |
   v
Linked Animation Layer selected by equipped-weapon-archetype tag
   |
   v
Additive aim-offset + Motion Warping applied for traversal/aiming
   |
   v
RepAnimMontage (standard engine replication) keeps montage playback in sync across clients
```

**UI data flow**
```
Replicated gameplay state changes (OnRep_ / Attribute change delegate)
   |
   v
Gameplay Message Subsystem broadcast (local, per-machine)
   |
   v
ViewModel (per-local-player UObject) updates its bound properties
   |
   v
Widgets bound to ViewModel via delegates -- widgets never hold actor references directly
```

**Client/server replication flow (general case)**
```
Client Input -> PlayerController -> (local prediction where applicable: movement/GAS) 
   |
   v Server RPC (reliable, validated)
Server: authoritative state mutation (component/ASC/subsystem)
   |
   v
Replicated properties change -> engine replication -> OnRep_ on all relevant clients
   |
   v
Gameplay Message / delegate broadcast -> UI/Animation/VFX react locally, per machine
```

---

## STEP 16 — Final Recommendation

1. **Recommended architecture:** C++-first, composition-over-inheritance Character built from focused ActorComponents; GAS used specifically for Health/Stamina/Weapon-actions/Status-effects (not for inventory, not for match flow); Gameplay Tags as the universal state-identity layer; State Tree + EQS + Smart Objects for AI; slot+weight hybrid inventory; Ability+Component+custom-CMC-mode hybrid for grapple; custom CMC modes for all traversal; dedicated server as the only shipping topology, EOS for sessions; SaveGame-backed persistence through the vertical slice behind an interface seam, backend service after.

2. **Architecture rejected:** full Lyra-style Game Feature Plugin/Experience modular architecture (over-engineered for one dev, one map, pre-launch); Tarkov-style spatial grid inventory (wrong reference point and too slow to build solo); Motion Matching for MVP (data-curation cost without payoff yet); Iris replication (unproven ROI, migration risk); pure Behavior-Tree-only AI (State Tree hybrid scales better for the archetype variety this brief implies); building the grapple as a standalone actor or pure component (both fight the movement-prediction pipeline that a custom CMC mode gets for free).

3. **Five highest-risk systems:** (1) Grapple networking, (2) Inventory transaction/dupe-safety, (3) Lag-compensated hit registration, (4) Persistence/save integrity, (5) AI performance at scale.

4. **First ten concrete implementation tasks:**
   1. Create `.uproject`, module scaffold, Target.cs files, verify it opens/compiles in your actual installed engine version.
   2. Implement `AWSGameMode`/`AWSGameState` skeleton + `EWSMatchPhase` enum.
   3. Implement `AWSPlayerController`/`AWSPlayerState` skeleton, ASC on PlayerState.
   4. Implement `AWSCharacter` + `UWSCharacterMovementComponent` (empty custom-mode stubs for now), verify 2-client replicated movement in PIE.
   5. Implement `UWSHealthSet`/`UWSStaminaSet` + facade components, one test Gameplay Effect that deals damage, verify replication to both clients.
   6. Implement `AWSWeapon` base + one Hitscan subclass + `UWSWeaponDefinition`, one fire Ability, verify a shot damages a target across the network.
   7. Implement lag-compensated hit trace (the rewind buffer) before considering weapons "network tested," not after.
   8. Implement Downed/Revive as GAS states + a channeled revive Ability, verify interrupt-on-damage.
   9. Implement `FWSItemInstance`/`UWSItemDefinition` + `UWSInventoryComponent` with the single transaction funnel function, write the dupe-attempt automation test immediately alongside it.
   10. Implement `AWSExtractionManager` + one extraction zone + the snapshot-based stash-merge call into a SaveGame-backed `UWSStashSubsystem`.

5. **What to build first:** the foundation layer (items 1–5 above) — nothing else is meaningfully testable until replicated movement and replicated Health exist.

6. **What to avoid building early:** any UI polish beyond functional placeholders, any content beyond the vertical-slice list, Motion Matching, Replication Graph, a shared social hub, crafting depth, cosmetic economy — all explicitly deferred per the risk register and vertical slice definition.

7. **Recommended vertical slice:** as specified in Step 11 — one raid map, one hub, one character, three weapons, one backpack tier, 2–3 AI archetypes, full downed/revive, sprint/slide/mantle/vault traversal, functional (if unpolished) grapple, one extraction zone, SaveGame-backed stash transfer, minimal progression, functional multiplayer UI.

8. **When to begin dedicated-server testing:** the moment replicated movement exists (Milestone 2) — not "later," because listen-server testing hides authority bugs (things that quietly work only because the host happens to also be a client) that only surface once a true dedicated server (no local player) runs the GameMode. Run at least a weekly dedicated-server smoke test from Milestone 2 onward.

9. **When backend persistence should replace local SaveGame:** the moment you run your first playtest with players you do not personally control the client build for — i.e., the moment strangers (or even trusted friends on their own machines) can modify their local save file. This is not a "post-launch" decision; it is a "before your first external playtest" decision. Through solo development and trusted-internal testing, SaveGame behind the `IWSPersistenceProvider` interface is correct and efficient; the interface seam (built in Milestone 8, not retrofitted later) is what makes the swap a same-day task instead of a rewrite.

10. **Most likely reason this project fails, and how to prevent it:** **scope creep disguised as "just one more system before the vertical slice"** — extraction shooters have an unusually large system checklist (this brief alone lists over a dozen major systems), and it is extremely easy for a solo developer to keep adding breadth (more weapons, more AI archetypes, a shared hub, crafting depth) instead of driving the *existing* systems from "prototype" to "network tested" to "production ready." The prevention is procedural, not technical: hold the Step 11 vertical-slice list as a literal hard boundary, log every tempting addition to a deferred-features list instead of building it, and treat the checkpoint reviews between milestones (Step 10 roadmap) as real go/no-go gates rather than a formality — if a milestone isn't at "network tested" by its checkpoint, the next milestone does not start until it is.
