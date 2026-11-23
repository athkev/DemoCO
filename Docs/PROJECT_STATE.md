# Project state

Read this first in every session. Claude updates it at the end of every session.

- Updated: 2026-11-23
- Milestone: M1 Spikes. Spike C done (provisional). Spike B done (provisional, awaiting your look at the walls; see `DECISIONS.md` Baker result). Spike A: sync scenarios S1 to S4 pass (listen server, 2 clients, late joiner). Still open: shaking, many groups, network emulation, Chaos comparison, Spike A decision. Group boxes built and tested (host-client distance 0.6 cm settled, about 15 bytes per update, none after sleep, late joiner matches). Event bytes measured (32 to 88 bytes per event, snapshot 178 bytes at 10 m)
- Last good commit: see `git log` on `main` (not tracked here)
- Branch: `feature/m1-spike-a`. Uncommitted: Spike A byte counter in `SpikeAWall.cpp`, group box code (`SpikeAGroup.*`, edits to `SpikeAWall.*` and `SpikeAConsole.cpp`; built and tested 2026-11-23), docs. Spike B files (`Source/DemoCoEditor/`, `DemoCo.uproject`, `DemoCoEditor.Target.cs`) may also be uncommitted

## How to run
Open `DemoCo.uproject` in Unreal Engine 5.8.3 (Launcher build). The MCP server listens on port 8000 (see `SETUP_NOTES.md`). Paste the prompt from `NEXT_STEPS.md` into Claude Desktop.

## Done
- Design decisions approved and recorded in `DECISIONS.md`; Appendix B defaults confirmed
- Design review (2026-11-18) applied: replication model, fracture pattern, rendering intent, milestone changes. Later same day: pattern revised to irregular baked cells with accepted aim offset (lattice kept as fallback). See the change log in `DECISIONS.md`
- Docs skeleton in `Docs/` (README, DECISIONS, ARCHITECTURE, SETUP_NOTES, PROGRESS, NEXT_STEPS)
- Day-0 items 1 to 6 and 8 pass; item 7 fallback by design. Details in `SETUP_NOTES.md`
- Git LFS installed and `.gitattributes` added by you
- Spike B (2026-11-22): built, tests pass, `DemoCo.SpikeB.Run` met all criteria (100% leaves in range, 20/20 seeds). Irregular cells proposed as default. Details in `DECISIONS.md`
- Spike C (2026-11-19): `Source/DemoCo/Destruction/Spikes/SpikeCConsole.cpp` measures instanced-mesh and awake-proxy cost. Holding 100k intact instances is cheap (about 1 ms); sustained hiding is not (about 20 ms over intact at 1000/s, chunked). Details in `DECISIONS.md` and `PROGRESS.md`

- Spike A (2026-11-23): `Source/DemoCo/Destruction/Spikes/SpikeA*.cpp/.h` (wall actor, console commands, layout test). In PIE with a listen server and 2 clients, scenarios S1, S2, S3 give identical hash and seq on host and clients (S1 `cf48e94d`, S2 `bb5b29ae`, S3 `739fb1bb` with 1 detached group). S1 also equals the standalone hash, so the solver is deterministic. A client added after S3 reported the same hash, seq 6 and 1 group (S4 pass)

## Next
See `NEXT_STEPS.md`. In short: commit Spike A (and Spike B and C if not yet), then finish Spike A: bandwidth, network emulation, settle checks, Chaos comparison. The old-test-actor cleanup and the LFS check are still open.

## Broken or blocked
- Nothing blocking.

## Known leftovers
- Spike C code (`Source/DemoCo/Destruction/Spikes/SpikeCConsole.cpp`) is throwaway. `DemoCo.Build.cs` gained `RenderCore` and `RHI` for it. Remove both when the spike result is no longer needed.
- `Source/DemoCo/Destruction_structure/` (`DestructionTestActor.h/.cpp`) is an old script and is to be removed. `Content/Destruction/BP_DestructionTestActor` derives from it and is referenced by one placed actor in `Lvl_FirstPerson` (external actor file `/Game/__ExternalActors__/FirstPerson/Lvl_FirstPerson/A/51/GMOKKWU7H1980ID08AXZ2R`). Not removed yet; see `NEXT_STEPS.md`.
- `DemoCoCharacter` contains a prototype vault (`VaultCheck`, `Server_VaultTo`). It is untested, allows up to 200 cm (the design says about 120 cm), uses a server-only `LaunchCharacter` that will rubber-band remote clients, and only traces WorldStatic and WorldDynamic. It is replaced in M3.
- `DemoCoGameMode.cpp` contains a template-era stub log line (`Day0 LiveCoding test`). The project's default game mode is still the template's `BP_ShooterGameMode`. Left as found.
- Template rendering config is still on (Lumen, hardware ray tracing, Substrate, virtual shadow maps). Reviewed in Spike C; changes need your approval.
- `Build.cs` still lists `GeometryCollectionEngine` and `FieldSystemEngine` for the old test actor. Keep until Spike A is done.
- Template folders `Variant_Horror` and `Variant_Shooter` are unused by the design (no AI). Optional cleanup later.

## Open decisions
- Whether to remove the old destruction test actor on its own branch (see `NEXT_STEPS.md`)
- Spike results decide: irregular-cell hierarchy versus lattice fallback (look and bakeability), Chaos versus custom for group simulation, and how to hide instances cheaply (rendering representation is provisional)
- Whether to apply the rendering config change (Lumen, SSR, virtual shadow maps off; about 5 ms saved on the test machine). Needs your approval
