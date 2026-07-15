# WeightShooter — Implementation Roadmap (Step 10)

Solo developer + AI coding assistant (Claude Code / Codex). Dependency-ordered, not feature-excitement-ordered — matches `Docs/TechnicalDesignDocument.md` Step 9.

**Scoping note, stated explicitly rather than faked:** Milestones 1–3 (the first three weeks) are given literal day-by-day granularity because that's the work starting tonight/tomorrow and the sequencing risk is highest there. Milestones 4–14 are given **week-by-week** granularity with the same per-entry fields (objective, why-now, work breakdown, tests, deliverable, definition of done, failure points, git checkpoint, delegable AI task). A literal day-by-day schedule for a 4–6 month solo project would be several hundred near-duplicate entries with no added information — that would be padding, not planning. Every week below still distinguishes **Prototype complete / Feature complete / Network tested / Production ready / Polished**, per instructions.

Git convention: `main` never receives direct commits. Work happens on `feature/<milestone-slug>` branches, merged to `develop` at each milestone checkpoint after the Definition of Done is met; `develop` merges to `main` only at stage boundaries (Prototype-complete tags at minimum). Tag every milestone completion: `git tag milestone-N-complete`.

---

## MILESTONE 1 — Technical Foundation (Week 1)

**Objective:** A compiling, source-controlled UE5 project with a server-authoritative GameMode/GameState/PlayerController/PlayerState skeleton, opens and PIEs with 2 clients.
**Why now:** everything else in the dependency graph sits on top of this; nothing is testable before it exists.

### Day 1
- Primary objective: project scaffold compiles and opens in the editor.
- C++: `.uproject`, `Target.cs` x2, `WeightShooter.Build.cs`, empty module `WeightShooter.h/.cpp`. (Done tonight — see `Source/` in this repo.)
- Blueprint: none yet.
- Data: none yet.
- Networking: none yet.
- Animation/UI: none.
- Tests: does it compile; does the editor open without errors.
- Multiplayer tests: none yet.
- Deliverable: project opens in UE 5.4 editor with no compile errors.
- Definition of done: **Prototype complete.**
- Common failure points: wrong module dependency list in Build.cs (missing `GameplayAbilities`/`GameplayTags`/`GameplayTasks` if you add GAS now vs. later — recommendation: add them now, Milestone 1, even before you use them, to avoid a mid-project module-dependency churn); Target.cs targeting the wrong engine association.
- Git checkpoint: `feature/foundation-scaffold` → initial commit.
- Delegable AI task: *"Given this Build.cs and Target.cs pair, verify module dependencies are correct for a project that will use GameplayAbilities, GameplayTags, GameplayTasks, EnhancedInput, AIModule, StateTreeModule, GameplayStateTreeModule, and NetCore — list anything missing."*

### Day 2
- Primary objective: `AWSGameMode` + `AWSGameState` skeleton, `EWSMatchPhase` enum, a blank test map.
- C++: GameMode/GameState classes (see `Source/WeightShooter/Public/Core/`).
- Blueprint: `BP_WSGameMode` child assigning the test map's GameMode.
- Data: none yet (MatchConfig Data Asset comes Milestone 7).
- Networking: none yet (GameState replication verified Day 4).
- Tests: does the map load with the correct GameMode active (log the class name in `BeginPlay`).
- Deliverable: test map boots with correct GameMode/GameState pairing.
- Definition of done: **Prototype complete.**
- Common failure points: forgetting to set `GameStateClass` on the GameMode; DefaultGameMode not overridden in `DefaultEngine.ini` or map's World Settings, silently falling back to `AGameModeBase` default.
- Git checkpoint: continue `feature/foundation-scaffold`.
- Delegable task: *"Write a C++ Automation Test that loads DevTest map and asserts GetWorld()->GetAuthGameMode() is exactly AWSGameMode and GetGameState<AWSGameState>() is non-null."*

### Day 3
- Primary objective: `AWSPlayerController` + `AWSPlayerState` skeleton, `IAbilitySystemInterface` wired on PlayerState.
- C++: PlayerController/PlayerState classes, `UAbilitySystemComponent*` on PlayerState.
- Blueprint: none yet.
- Data: none.
- Networking: verify PlayerState is created per-connection and persists across a test respawn (spawn/destroy a placeholder pawn manually).
- Tests: log ASC validity in `PostInitializeComponents`.
- Deliverable: PlayerState reliably owns a valid, replicated ASC.
- Definition of done: **Prototype complete.**
- Common failure points: initializing ASC actor info in the wrong place (must happen in both `PossessedBy` on the pawn *and* `OnRep_PlayerState` on the client — a near-universal GAS multiplayer gotcha).
- Git checkpoint: continue same branch.
- Delegable task: *"Given AWSPlayerState with a UAbilitySystemComponent member, write the standard PossessedBy/OnRep_PlayerState ASC actor-info initialization pattern for a PlayerState-owned ASC, both server and client paths."*

### Day 4
- Primary objective: `AWSCharacter` exists with a custom `UWSCharacterMovementComponent` (empty custom-mode stubs), replicated movement works with 2 PIE clients.
- C++: Character + CMC subclass (constructor override of `CharacterMovementComponentName`).
- Blueprint: `BP_WSCharacter` child with a placeholder mesh (Mannequin).
- Data: none.
- Networking: **first real multiplayer test** — 2 PIE clients, verify both see each other move correctly with default replication.
- Tests: manual — move one client, confirm other client sees smooth replicated motion.
- Multiplayer tests: 2-client PIE session, confirm no rubber-banding at default (0ms) latency.
- Deliverable: two players can walk around and see each other.
- Definition of done: **Prototype complete**, movement itself already **network tested** at baseline latency (real network testing at higher latency happens Milestone 5 once custom modes exist).
- Common failure points: forgetting the CMC subclass constructor override entirely (silently uses default `UCharacterMovementComponent`, custom modes added later then mysteriously "don't exist" — catch this now, not in Milestone 5).
- Git checkpoint: merge `feature/foundation-scaffold` → `develop`, tag `milestone-1-complete` once Day 5 review passes.
- Delegable task: *"Write the ACharacter-derived constructor pattern that overrides CharacterMovementComponentName to install a custom UWSCharacterMovementComponent subclass, with a byte-enum stub for future custom movement modes (Mantle/Vault/Climb/Grapple/Slide) and empty PhysCustom dispatch."*

### Day 5 — **Checkpoint / Architecture Review**
- No new feature work. Review: does the module structure match Step 8, does the GAS wiring match Step 6, is the branch/tag discipline being followed. **Do not start Milestone 2 until this passes.**
- Deliverable: signed-off Milestone 1, `develop` branch reflects it, tag created.

---

## MILESTONE 2 — Multiplayer Character Prototype (Week 2)

**Objective:** Health/Stamina exist as GAS AttributeSets with working replicated damage/heal and stamina drain/regen, tested across 2 dedicated-server clients (first real dedicated-server test, per Step 16 recommendation #8).

### Day 1
- Objective: `UWSHealthSet`/`UWSStaminaSet` attribute definitions + one test `GameplayEffect` (instant damage).
- C++: AttributeSet classes, replication functions (`GetLifetimeReplicatedProps`, `OnRep_Health` etc. per standard GAS AttributeSet pattern).
- Data: `GE_TestDamage` Blueprint asset.
- Tests: unit test applying the GE, asserting Health decreases by the expected amount.
- Deliverable: applying the test GE from a console command lowers Health, replicates to both clients.
- DoD: **Prototype complete.**
- Failure points: forgetting `ReplicatedUsing` + registering the attribute in `GetLifetimeReplicatedProps`; forgetting to call `Init()` on the ASC's attribute sets.
- Git checkpoint: `feature/health-stamina`.
- Delegable task: *"Generate a UAttributeSet subclass for Health/MaxHealth with the standard GAMEPLAYATTRIBUTE_PROPERTY_GETTER/GAMEPLAYATTRIBUTE_REPNOTIFY boilerplate macros and the OnRep functions, following the ARPG/ActionRPG sample pattern."*

### Day 2
- Objective: `UWSHealthComponent`/`UWSStaminaComponent` facades, delegates for `OnHealthChanged`/`OnDowned`/`OnDied`.
- C++: facade components binding to ASC attribute-change delegates in `BeginPlay`.
- Tests: manual — trigger damage via console, confirm delegate fires (log statement).
- Deliverable: gameplay code can react to health changes without touching GAS internals directly.
- DoD: **Prototype complete.**
- Git checkpoint: continue branch.
- Delegable task: *"Write an ActorComponent that finds the owning Character's ASC (via PlayerState per our architecture), binds to the Health attribute's OnAttributeChanged delegate, and exposes a simple multicast delegate OnHealthChanged(float NewValue, float Delta)."*

### Day 3
- Objective: Stamina drain-on-sprint + delayed regen via GameplayEffects.
- C++: periodic GE for drain, infinite periodic GE for regen, tag-gated delay.
- Blueprint: `GE_StaminaDrain_Sprint`, `GE_StaminaRegen`.
- Tests: manual sprint test, confirm stamina drains and regenerates with delay.
- Deliverable: sprinting costs stamina; stopping regenerates after a delay.
- DoD: **Feature complete** (single-client).
- Git checkpoint: continue branch.
- Delegable task: *"Design a GameplayEffect pair for a delayed-regen resource: an instant/periodic drain effect that also applies a 'regen blocked' tag with a duration, and an infinite periodic regen effect gated by the absence of that tag."*

### Day 4
- Objective: **first dedicated-server test.** Package a `-server`/`-game` split test (or run `UnrealEditor.exe <Project> -server -log` + separate client instances) with 2 real clients connecting to a genuine dedicated server process (not listen server).
- Networking: verify Health/Stamina replicate correctly with no local player on the server process.
- Tests: repeat Day 1–3 tests against the dedicated server build specifically.
- Deliverable: dedicated server smoke test passes for Health/Stamina.
- DoD: **Network tested.**
- Failure points: this is exactly where "it worked on listen server" authority bugs surface — if something breaks here that worked in PIE, that's the signal the feature was quietly relying on host-equals-client behavior.
- Git checkpoint: merge `feature/health-stamina` → `develop`.
- Delegable task: *"Write the command-line invocation and a short checklist for running a genuine dedicated server test locally for this project (server process + 2 client processes, no listen-server shortcuts)."*

### Day 5 — Checkpoint
- Review against Milestone 2 DoD. Tag `milestone-2-complete`.

---

## MILESTONE 3 — Combat Prototype (Week 3)

**Objective:** One hitscan weapon, fire/reload as Gameplay Abilities, server-validated damage applied to a target's HealthSet, tested on dedicated server.

### Day 1
- Objective: `AWSWeapon` base + `AWSWeapon_Hitscan` subclass + `UWSWeaponDefinition` Primary Data Asset.
- C++: weapon actor classes; Data: one `DA_Weapon_Rifle` asset.
- Deliverable: weapon actor can be spawned and attached to a character socket.
- DoD: **Prototype complete.**
- Git checkpoint: `feature/combat-prototype`.
- Delegable task: *"Write an actor base class AWSWeapon with a UWSWeaponDefinition* data reference, a skeletal mesh component, and a virtual Fire() function; then a AWSWeapon_Hitscan subclass implementing Fire() via a line trace."*

### Day 2
- Objective: `GA_FireWeapon` Ability, granted on equip, cooldown/ammo-gated.
- C++: GameplayAbility subclass, ability granted/removed on `UWSCombatComponent::EquipWeapon`.
- Tests: single-client fire test, confirm ammo decrements, cooldown enforced.
- Deliverable: weapon fires with correct rate-of-fire and ammo gating.
- DoD: **Feature complete** (single-client).
- Git checkpoint: continue branch.
- Delegable task: *"Write a GameplayAbility that on activation checks ammo count on the associated item instance, applies a cooldown GameplayEffect keyed to a Weapon.Cooldown tag, and calls the owning weapon actor's Fire() only on the server (CommitAbility pattern)."*

### Day 3
- Objective: server-validated hit → `GameplayEffect(Damage)` applied to target's HealthSet.
- C++: `Server_ProcessHit` function, damage GE application.
- Tests: 2-client PIE test — client A shoots client B, confirm B's Health decreases on both machines.
- Deliverable: functioning networked gunfight between two players.
- DoD: **Feature complete** (multiplayer, not yet lag-compensated).
- Git checkpoint: continue branch.

### Day 4
- Objective: lag-compensated hit trace (rewind buffer) — **do not skip, per Step 4.3.**
- C++: per-character position/rotation ring buffer on the server, rewind-and-trace in `Server_ProcessHit`.
- Tests: 150–250ms latency emulation (`Net PktLag`), confirm hits register against the shooter's perceived target position, not the server's current position.
- Deliverable: fair hit registration under emulated latency.
- DoD: **Network tested.**
- Failure points: unbounded rewind window (must clamp, e.g., max ~1s) — an unclamped rewind is itself an exploitable/DoS-adjacent surface.
- Git checkpoint: merge `feature/combat-prototype` → `develop`.
- Delegable task: *"Implement a fixed-size ring buffer of {Timestamp, CapsuleLocation, CapsuleRotation} per character on the server, and a RewindAndTrace function that clamps requested rewind time to a maximum of 1 second before performing the trace against historical positions."*

### Day 5 — Checkpoint
- Review, tag `milestone-3-complete`. **This is the last literal day-by-day milestone** — Milestones 4+ continue at week granularity below.

---

## MILESTONE 4 — Health/Downed/Revive Integration (Week 4)

- Objective: full Downed → bleed-out → Revive/Death loop working end-to-end, multiplayer.
- Work: `State.Downed` GE, bleed-out `FTimerHandle`, `GA_Revive` channeled ability with `WaitGameplayEvent` interrupt-on-damage, `AWSLootableRemains` spawn on death.
- Networking: 2+ client test — downed player, teammate revives, interrupted revive test, death-without-revive test.
- Tests: automation test for interrupt logic; manual multiplayer test for feel/timing.
- Deliverable: a full downed/revive loop playable by 2 real clients on a dedicated server.
- DoD target for week end: **Network tested.**
- Failure points: forgetting to block weapon Abilities while `State.Downed` is active (tag-blocked abilities, not an if-check scattered in every ability).
- Git checkpoint: `feature/downed-revive` → `develop`, tag `milestone-4-complete`.
- Delegable task: *"Write a channeled GameplayAbility for revive that uses AbilityTask_WaitGameplayEvent to listen for a 'damage taken by reviver' event and cancels itself if received before the channel completes."*

## MILESTONE 5 — Traversal & Grapple Prototype (Week 5–6)

- Week 5: sprint/slide/mantle/vault as `UWSCharacterMovementComponent` custom modes + `UWSTraversalComponent` detection traces + Motion Warping for mantle/vault alignment. DoD: **Feature complete** single-client by end of week, **network tested** (2-client, latency-emulated) by Milestone checkpoint.
- Week 6: Grapple prototype (isolated test map first, per Step 9 "likely needs a throwaway prototype" flag) → then wired as `GA_Grapple` + `UWSGrappleComponent` + `CMOVE_Grapple`. DoD: **Prototype complete** in isolated map by mid-week, **feature complete** wired into the real character by week end.
- Multiplayer tests: both weeks require 150–250ms latency emulation testing before sign-off — this is the single highest-risk system in the register.
- Git checkpoints: `feature/traversal`, then `feature/grapple`, both merged to `develop` with individual milestone tags.
- Delegable tasks: *"Implement PhysCustom dispatch for CMOVE_Mantle that plays a root-motion montage with a Motion Warping target computed from a ledge-detection trace result."* / *"Prototype grapple pull/swing velocity integration as a standalone test pawn class before wiring it into the shared CharacterMovementComponent, so the physics feel can be tuned in isolation."*

## MILESTONE 6 — Inventory & Backpack (Week 7–8)

- Week 7: `UWSItemDefinition`/`FWSItemInstance`/`UWSBackpackDefinition`, `UWSInventoryComponent` with `FFastArraySerializer`, the single transaction funnel function (`Server_RequestTransferItem`). DoD: **Feature complete**, dupe-attempt automation test written and passing (zero successful dupes across 1,000 scripted attempts, per Step 12 pass criteria).
- Week 8: drag-drop UI (functional, not styled), loot container actor, equip/holster slots. DoD: **Network tested** with 2 clients looting the same container simultaneously (race-condition check on the funnel function).
- Git checkpoints: `feature/inventory`, tag `milestone-6-complete`.
- Delegable task: *"Write an automation test that fires 1000 rapid, potentially-replayed Server_RequestTransferItem RPCs with the same InstanceGUID from a single client and asserts the item exists in exactly one container afterward, never duplicated."*

## MILESTONE 7 — Extraction Loop (Week 9)

- Work: `AWSExtractionManager`, `AWSExtractionZone`, `EWSMatchPhase` full state machine, `UWSMatchConfig` Data Asset, snapshot-based extraction (no client-supplied reward data — structural code-review checkpoint here specifically).
- Tests: functional test for full deploy→loot→extract cycle; scripted-fabricated-RPC test asserting no client path can reach the persistence write (Step 12 criterion).
- DoD: **Network tested** with 2+ clients completing a full raid cycle.
- Git checkpoint: `feature/extraction`, tag `milestone-7-complete`.
- Delegable task: *"Audit every RPC and public function on AWSExtractionManager and UWSInventoryComponent and confirm none accept a client-supplied item/reward payload as the source of truth for a persistence write — report any that do."*

## MILESTONE 8 — Persistent Stash (Week 10)

- Work: `UWSStashSubsystem` implementing `IWSPersistenceProvider`, `UWSSaveProfile` (SchemaVersion'd), extraction→stash merge wired to the real subsystem (replacing any Milestone 7 stub).
- **This week is where the interface seam (Step 11.4 recommendation) gets built — do not skip it even though only SaveGame exists right now.**
- Tests: save/load roundtrip automation test; schema-migration test (bump SchemaVersion, verify a V1 save loads correctly into V2 code); fault-injection test (simulate a failed merge, verify raid inventory isn't silently lost).
- DoD: **Production ready** for the SaveGame-backed prototype scope (i.e., correct and safe for solo/trusted-internal use — see TDD Step 16.9 for exactly when this must be replaced).
- Git checkpoint: `feature/stash-persistence`, tag `milestone-8-complete`.
- Delegable task: *"Design IWSPersistenceProvider with LoadStash/SaveStash/MergeExtraction, implement a SaveGame-backed version, and write a schema migration function stub that the load path always calls before returning data to callers."*

## MILESTONE 9 — AI Combat (Week 11–12)

- Week 11: `AWSAICharacter`/`AWSAIController`, State Tree asset for one archetype (ranged patrol→combat), Perception config, EQS cover query. DoD: **Prototype complete** for one archetype.
- Week 12: second archetype (melee rusher), `GroupCoordinator` for basic squad claim/release, spawn/despawn via AI Spawn Director. DoD: **Feature complete** for 2–3 archetypes, stress-tested to vertical-slice actor counts (~20–30 concurrent), **network tested** (AI decisions are server-only by construction — verify clients never diverge in perceived AI state).
- Git checkpoints: `feature/ai-archetype-ranged`, `feature/ai-archetype-melee`, tag `milestone-9-complete`.
- Delegable task: *"Author a State Tree asset structure (in pseudocode/state graph description) for Patrol -> Investigate -> Combat -> Search with EQS-scored cover selection in the Combat state, suitable for a ranged AI archetype."*

## MILESTONE 10 — Progression (Week 13)

- Work: `UWSProgressionSubsystem`, XP Curve Table, one visible character level, incremental-raid XP + extraction bonus + death-XP-retention rule (per TDD 4.12), all server-funneled.
- Tests: exploit test — scripted client attempting to call XP-granting functions directly must fail (no client-reachable surface).
- DoD: **Network tested.**
- Git checkpoint: `feature/progression`, tag `milestone-10-complete`.
- Delegable task: *"Implement Server_GrantXP(APlayerState*, float Amount, FGameplayTag Source) on UWSProgressionSubsystem, confirm there is no BlueprintCallable/Exec path reachable from client code, and add an automation test asserting this."*

## MILESTONE 11 — Animation Integration (Week 14–15)

- Work: Main AnimBP, Linked Animation Layers per weapon archetype (rifle/pistol/shotgun/melee/unarmed), additive aim-offset, IK, Motion Warping refinement pass on traversal/grapple/revive-alignment.
- DoD: **Polished** for the vertical-slice weapon/traversal set (this is explicitly a polish-stage system per Step 9 — do not start it earlier than this).
- Git checkpoint: `feature/animation-integration`, tag `milestone-11-complete`.
- Delegable task: *"Given the existing weapon-archetype tag set, scaffold Linked Animation Layer interface functions for Idle/Fire/Reload/ADS per archetype."*

## MILESTONE 12 — UI Integration (Week 16)

- Work: CommonUI HUD (health/stamina/ammo/interaction/extraction timer/downed-revive), inventory/stash screens wired to real ViewModels and Gameplay Message broadcasts (replacing any functional-only placeholders from Milestone 6).
- DoD: **Polished** for vertical-slice screens.
- Git checkpoint: `feature/ui-integration`, tag `milestone-12-complete`.

## MILESTONE 13 — Vertical Slice Assembly (Week 17–18)

- Work: assemble everything above into the single raid map + hub, content pass to the vertical-slice list exactly (Step 11) — no additions.
- Tests: full multi-client playtest (4–6 clients ideally), every Step 12 exploit test re-run against the assembled build, dedicated-server soak test (multi-hour session, watch for memory/perf drift).
- DoD: **Production ready** for vertical-slice scope specifically (not the full game).
- Git checkpoint: `release/vertical-slice-1.0`, tag `milestone-13-complete`.

## MILESTONE 14 — Optimization & Stabilization (Week 19–20)

- Work: profile against Step 13's metric checklist at vertical-slice-scale actor/player counts, fix only what profiling actually shows, bug-fix pass from playtest feedback.
- DoD: **Polished**, ready for a broader external playtest (at which point, per TDD Step 16.9, backend persistence must replace SaveGame before letting untrusted players in).
- Git checkpoint: tag `milestone-14-complete` / `vertical-slice-final`.

---

## Weekly Checkpoint Discipline

At every milestone boundary above: stop, do not start the next milestone's branch until the current one's Definition of Done is actually met (not "close enough"). This is the procedural fix for the #1 failure risk identified in the TDD (scope creep / breadth-before-depth) — treat these as real go/no-go gates.
