# Next steps and session prompt

Updated: 2026-11-22. Claude rewrites the "Next steps" section at the end of every session. `PROJECT_STATE.md` holds status; this file holds the plan and the prompt to paste.

## Next steps

### 0. Spike B: DONE 2026-11-22 (provisional)
Tests pass, run report meets all criteria (see `DECISIONS.md` Baker result). Viewport camera was set on the two walls (irregular on top, lattice 4.5 m below, debug lines at x 0-10 m, z 10 m). Tell Claude if you accept the look or want the lattice. `DemoCo.SpikeB.Clear` removes the lines. Commit when ready (step 1).

### 0b. Spike A: runtime (in progress, sync part passes 2026-11-23)
S1 to S4 pass with a listen server and 2 clients (identical hash and seq everywhere, late joiner matches). Event bytes are measured and small (see `PROGRESS.md`). Not done, because the spike has no group simulation: group transform replication, deadband and settle rules, shaking and late-join checks on moving groups, and the Chaos Geometry Collection comparison. **Built and tested 2026-11-23: group boxes replicate, settle and late-join correctly (see `PROGRESS.md`; about 15 bytes per update, about 47 updates per fall, none after sleep).** Three groups falling one after another all settled and stopped replicating (2026-11-23 evening). Remaining for Spike A: contact between falling groups and waking a settled group (needs a code change so groups can be hit), network emulation, the cut-edge group scenario, Chaos comparison, then record the Spike A decision in `DECISIONS.md`. Earlier note, now done: **Code written 2026-11-23, NOT YET BUILT** (needs a rebuild with the editor closed, because of the new `UCLASS`): `Source/DemoCo/Destruction/Spikes/SpikeAGroup.h/.cpp` (one simulated box per detached group; engine movement replication; clients count updates and serialized bits), `SpikeAWall.h/.cpp` (`SpawnGroupActor`, called from `HostHit`), `SpikeAConsole.cpp` (`DemoCo.SpikeA.Groups`, `Clear` also removes groups). Test after the build: start PIE (listen server, 3 players), `DemoCo.SpikeA.Spawn`, `DemoCo.SpikeA.Scenario S3`, then `DemoCo.SpikeA.Groups` at about 0.3 s and again at 5 s and 10 s. Pass = group boxes exist on host and every client, host group asleep, max host-client distance small (report it), client update count stops growing once settled. Then add a client with Add Client and run `DemoCo.SpikeA.Groups` again: the late joiner must show the same location. Not covered: late join mid-fall (the fall takes about 0.5 s), the cut-edge group scenario (needs reading the model code), Chaos comparison.

**Chaos comparison scoping (2026-11-23, read-only checks, nothing built):** `GeometryCollectionPlugin`, `Fracture`, `PlanarCut`, `ChaosSolverPlugin`, `GeometryScripting`, `Dataflow`, `PythonScriptPlugin` are already enabled, so no plugin change is needed. `AGeometryCollectionActor`, `UGeometryCollectionComponent`, `UGeometryCollectionFactory` and `UGeometryCollectionBlueprintLibrary` exist. No MCP toolset builds or fractures a Geometry Collection, so building the test wall means either the Fracture editor mode by hand in the UI, or new editor C++ in `DemoCoEditor` against the conversion and fracture APIs (API names not yet checked against 5.8.3 headers), plus anchoring the bottom row and applying strain from a damage source, each needing rebuilds. The group boxes in the current spike already run on Chaos rigid bodies, so "Chaos only for simulating detached groups" is already what Spike A tested.

**Chaos comparison, option 2 chosen and in progress (2026-11-23):** correction to the scoping above: the Geometry Collection component DOES have engine replication (`bEnableReplication`, `RepData`, `RepStateData` for broken bits and release velocities, `RepDynamicData` for tracked piece poses, `ReplicationAbandonAfterLevel`, `ReplicationMaxPositionAndVelocityCorrectionLevel`; off by default). So the comparison is: collection with engine replication on, same break on the host, do clients match, and how much does it send. Code written, NOT YET BUILT: `Source/DemoCo/Destruction/Spikes/SpikeAChaosConsole.cpp` with `DemoCo.SpikeA.GCAnchor [height]`, `GCHit x y z [radius] [strain]`, `GCDump` (works on a collection actor already placed in the level: a runtime-spawned one would not get `RestCollection` on clients). Dump compares the overall piece bounds per world, since there is no public per-piece transform accessor. Needs: you create the collection in Fracture mode (steps in the chat), commit and save, rebuild (new file, console commands), then Claude sets `bEnableReplication` and the actor's replication on the placed actor (editor-side change, needs your commit first) and runs PIE with 3 players.

Original plan: (1) add a simulated rigid body per detached group on the host (custom: one `UStaticMeshComponent` or proxy per group, physics on host only), (2) replicate one quantized transform per group with deadband, stopping once settled, (3) log bytes per second and awake groups, (4) run the S3 collapse plus a late join mid-fall and after settle, (5) compare against a Chaos Geometry Collection wall for divergence and bandwidth. Also add a scenario where a cut edge forms a group without destroying a piece. Committing Spike A code first is advised (step 1).

### 1. Commit Spike A and B code
```
git add Source DemoCo.uproject Docs
git commit -m "M1 Spike A: replicated wall, hash dump, S1-S4 sync scenarios; Spike B: baker"
```
If Spike A is on its own branch, commit there and Spike B separately.

### 2. Commit the design-review docs (you)
The docs changed on `feature/m0-setup` (DECISIONS, ARCHITECTURE, DEV_WORKFLOW_MCP, PROJECT_STATE, NEXT_STEPS, PROGRESS, SETUP_NOTES). M0 is done, so put this on its own branch; uncommitted changes carry over:
```
git switch -c docs/design-review
git add Docs
git commit -m "Docs: apply design review (replication model, fracture pattern, milestones)"
```
Review the diff first. Merge to `main` after review.

### 2. Finish the LFS setup (you, quick)
- Run `git lfs ls-files`. Any `.uasset` or `.umap` committed before LFS was set up is still in normal history; if some are, tell Claude, and the fix is `git lfs migrate import --include="*.uasset,*.umap"` (rewrites history, so do it before sharing the branch further).
- Consider adding to `.gitattributes`: `*.exr`, `*.jpg`, `*.jpeg`, `*.ogg`, `*.ttf`, `*.otf`, `*.blend`, `*.wem` if you use those.
- Consider adding to `.gitignore`: `.idea/`, `PackageBuild/`, `*.user`.

### 3. Cleanup: remove the old destruction test actor (needs your "go")
You approved removing the old `Destruction_structure` script. It touches assets and a level, so Claude waits for "go" before doing the Unreal side. Do it on its own branch, `feature/cleanup-old-destruction-test`, after the docs are merged.

What is involved (found by checking references):
- `Source/DemoCo/Destruction_structure/DestructionTestActor.h` and `.cpp`
- `Content/Destruction/BP_DestructionTestActor.uasset`, a Blueprint of that class
- One instance of that Blueprint placed in `Lvl_FirstPerson` (external actor file `__ExternalActors__/FirstPerson/Lvl_FirstPerson/A/51/GMOKKWU7H1980ID08AXZ2R`)

Order (the C++ goes last so the editor never loads a Blueprint with a missing parent):
1. **You:** create the branch and commit first (rollback point). Save everything in the editor.
2. **Claude, after "go":** delete the placed actor from `Lvl_FirstPerson` and save the level; delete `BP_DestructionTestActor`; confirm with `get_referencers` that nothing references it any more.
3. **You:** close the editor and delete the C++ files with Git: `git rm -r Source/DemoCo/Destruction_structure`. (Claude has no delete tool for source files.)
4. **You:** rebuild `Development Editor` from Visual Studio. Removing a class is not a Live Coding change.
5. Reopen the editor. Claude checks with `list_toolsets` and a read-only call, then reads `LogsToolset` for missing-class warnings when the level loads. Pass = clean build, no warnings, level loads.
6. **You:** commit. Suggested message: `Remove old destruction test actor`.

`Build.cs` keeps the Geometry Collection and Field System dependencies until Spike A is done.

### 4. M1 Spikes
Branches: `feature/m1-spike-a`, `-b`, `-c`, created by you. Claude proposes the plan for each (files, test, expected result) and waits for "go".
- **Spike C (rendering and cost): DONE 2026-11-19, provisional.** See `DECISIONS.md` Rendering section. Open follow-up inside the runtime work: cheap instance hiding (batch hides, no per-update dirty, 1-player PIE).
- **Spike B (baker), next:** can Geometry Script or fracture/Dataflow be driven from editor code to bake an irregular-cell hierarchy (leaves about 1 m, adjacency stored, aim offset within about 0.5 m), and does it look like The Finals. Compare with the lattice fallback (1 m leaves, jagged cuts). May need enabling a plugin, which needs your approval.
- **Spike A (runtime):** one wall, listen server plus 2 clients. Custom state and group replication is the baseline; compare Chaos Geometry Collection for one day. The removed script used Chaos field strain on a Geometry Collection and can be reread from git history.
- Set budgets: pieces, awake groups, bytes per second.
- Done when `DECISIONS.md` records the runtime, rendering representation and baker approach.
- Optional, needs approval: set editor Play settings to 3 to 4 players (listen server) so Day-0 item 6 covers the full 4-player case.

## Prompt for Claude Desktop

Paste this at the start of every new chat. Prerequisites: editor open on `DemoCo.uproject`, MCP server running (port 8000), filesystem connector scoped to `E:\unity\projects\DemoCo`.

```
Project folder: E:\unity\projects\DemoCo (UE 5.8.3, C++). MCP server: http://127.0.0.1:8000/mcp.
Read CLAUDE.md, Docs/PROJECT_STATE.md, Docs/NEXT_STEPS.md, Docs/DECISIONS.md and Docs/DEV_WORKFLOW_MCP.md.
Confirm the editor is reachable with list_toolsets. Then tell me the current milestone, the next task,
the plan for this session in a few lines, and the test that will prove it.
Do not change anything until I say go.
Rules: follow the approval rules in section 10 of DEV_WORKFLOW_MCP.md; keep changes small; write all docs
into Docs/; at the end of the session update PROJECT_STATE.md, NEXT_STEPS.md and PROGRESS.md and give me
the commit message and Git commands (I run Git).
```

Notes for the prompt:
- To start a specific task, add one line: `Task for this session: <task from Next steps>.`
- `call_tool` takes the bare tool name (for example `get_current_level`), not the prefixed one shown by `describe_toolset`.
- `AssetTools.read_file/write_file` only reach `Content/` and `Saved/`; use the filesystem connector for `Docs/` and `Source/`.
- Claude can edit and move files through the filesystem connector but cannot delete them; deletions of source files are done by you with Git.
- If `CompileLiveCoding` says `NoChanges` after a real edit, see the quirks in `SETUP_NOTES.md`.
