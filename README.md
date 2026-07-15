# WeightShooter

Multiplayer extraction-action shooter — dark cyberpunk / industrial sci-fi, Prometheus-inspired.

## Start here

- **`Docs/TechnicalDesignDocument.md`** — full architecture: game loop, technology evaluation, class/data architecture, folder structure, testing/performance/risk plans, ASCII diagrams, final recommendation.
- **`Docs/Roadmap.md`** — day-by-day (Weeks 1–3) then week-by-week implementation roadmap, dependency-ordered, with per-milestone Definition of Done and delegable AI-assistant tasks.

## Current state

Greenfield scaffold: `.uproject`, build targets (Game/Editor/Server), and the Milestone 1–2 foundation classes (`AWSGameMode`, `AWSGameState`, `AWSPlayerController`, `AWSPlayerState` with a PlayerState-owned `AbilitySystemComponent`, `AWSCharacter` + `UWSCharacterMovementComponent` with custom-mode stubs, and GAS-backed `UWSHealthSet`/`UWSStaminaSet` with `UWSHealthComponent`/`UWSStaminaComponent` facades).

**This code has not been compiled against an installed engine** (no Unreal Engine available in the environment that generated it). Before continuing:

1. Open `WeightShooter.uproject` in UE 5.4 (right-click → Generate Visual Studio project files, or open directly — it will prompt to build).
2. Verify the plugin list in `WeightShooter.uproject` matches what's actually installed (`GameplayAbilities`, `EnhancedInput`, `GameplayStateTree`, `OnlineSubsystem`/`OnlineSubsystemEOS`).
3. Fix any compile errors — this scaffold was hand-written to match the engine API surface as of 5.4, not machine-verified.
4. Create the first `DevTest` map under `Content/Maps/` per `Docs/Roadmap.md` Milestone 1, Day 2, and set it as `GameDefaultMap` in `Config/DefaultEngine.ini`.

Engine version (UE 5.4) is a stated assumption, not a verified constraint — see `Docs/TechnicalDesignDocument.md` header for the reasoning and what changes on newer versions.

Module/class naming: project prefix `WS` (`AWSCharacter`, `UWSHealthComponent`, …), per `Docs/TechnicalDesignDocument.md` Step 8.
