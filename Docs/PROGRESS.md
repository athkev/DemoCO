# Progress log

## 2026-11-23 (evening) - M1 Spike A: three groups, settle
**What changed:** no source changes. S3 plus four hits typed with `DemoCo.SpikeA.Hit` (bottom cells at x 62.5, 187.5, 812.5, 937.5, radius 50, damage 10000) made two more groups, so 3 groups in total (ids 0 to 2). The hits were typed one after another, so the groups fell about 1.5 to 3 s apart, not together.

**Results** (listen server, 3 players, one run): all 3 host bodies went to sleep (2.84 s, 3.82 s, 4.60 s after spawn). Client update counts were 46, 63 and 81 and did not change between two later dumps, so nothing replicates once settled and no group keeps another awake. Host to client distance 1.1 cm at the end (1.3 cm while one was still moving). Updates were 104 to 114 bits each, so about 190 updates, about 2.6 KB per client, for the three falls. The two new groups landed lying flat about 3.7 m to each side of the wall (a box 30 cm thick tips over).

**Limits:** not simultaneous, so no contact between falling groups, which is where shaking is most likely. Detached groups cannot be hit in the spike, so waking a settled group is untested. Loopback only, one run, no network emulation.

## 2026-11-23 (later) - M1 Spike A: group boxes replicate and settle
**What changed:** new `SpikeAGroup` actor (one physics box per detached group, host simulates, engine movement replication, clients count updates and serialized bits), `SpikeAWall::SpawnGroupActor` called from `HostHit`, `DemoCo.SpikeA.Groups` console command, `Clear` removes groups. Rebuilt by you (new `UCLASS`), no compile errors.

**Why and results** (listen server, 3 players, S3 on the 1000 cm wall, one run): S3 forms one group of 2 pieces, box 250 x 30 x 150 cm.
- Host and both clients had the box 0.9 cm apart at 1.6 s while it was still moving, and 0.6 cm apart after it settled.
- Host body went to sleep 2.73 s after spawn. Client update counts stayed at 47 between 7.8 s and 9.4 s, so replication stops once settled.
- Each movement update was 117 to 122 bits (about 15 bytes). One group's whole fall cost about 47 updates, about 700 bytes per client.
- A client added at 139 s received the box with one update (92 bits) and sat within 0.1 cm of the host.

**Limits:** one group, one run, loopback only, engine default physics replication with `NetUpdateFrequency` 30 (not tuned). Clients also simulate the body locally and get corrected, so the small distance partly reflects that. Not tested: late join mid-fall (fall is about 0.5 s), shaking (hitting a settled group), many groups at once, network emulation, the cut-edge group scenario, the Chaos Geometry Collection comparison. The group box does not collide with the wall's remaining pieces.

**New Unreal concepts:**
- *Replicated movement:* an actor with `SetReplicateMovement(true)` and a simulating root sends a quantized position, rotation and velocity; the engine stops sending when nothing changes.
- *Physics sleep:* a rigid body that stops moving is put to sleep by the physics engine and costs nothing until something wakes it.
- *Deferred spawn:* `SpawnActorDeferred` lets you set replicated properties before `BeginPlay`, so clients receive them in the first bunch.

## 2026-11-23 - M1 Spike A: sync scenarios S1 to S4 pass
**What changed:** no source, config or asset changes. Started PIE (listen server, 3 players, set by you in Play settings), spawned the Spike A wall with `DemoCo.SpikeA.Spawn`, ran `DemoCo.SpikeA.Scenario S1/S2/S3` and `Destruction.DumpHash` by typing into the Output Log Cmd box through `SlateInspectorToolset`, then you added a late client for S4. Docs updated: `PROJECT_STATE.md`, `NEXT_STEPS.md`.

**Why:** Spike A asks whether custom node state plus group replication stays identical across host and clients. Results: S1 `cf48e94d` (seq 1, 0 groups), S2 `bb5b29ae` (seq 1, 0 groups), S3 `739fb1bb` (seq 6, 1 group): host and both clients matched each time, dumped about 1 s after the hits. S1 equals the earlier standalone hash, so the solver is deterministic. The late client (4 worlds in total) reported `739fb1bb`, seq 6, 1 group, so the late-join snapshot works for this case.

**Limits:** one run each, loopback with no network emulation, a single wall, a single detached group. Bytes per second, settle and shaking behaviour, bad-network profiles and the Chaos comparison are not measured yet. The `Add Client` toolbar button did not respond to a simulated click, so you pressed it. After a new client window opens, the Cmd box needs the editor window brought to the front (`Windows select`) before `Type` works.

**New Unreal concepts:**
- *Late join:* a client that connects after state has changed receives the current replicated state when the actor is first replicated to it, instead of replaying events.
- *Hash comparison across PIE worlds:* every PIE client is its own world in one process, so one console command can read all of them and compare.

**Byte counter (same day, source change):** on `feature/m1-spike-a`, `ASpikeAWall::HostHit` now logs `SpikeA BYTES` with the binary size of each break event and of the snapshot (`FMemoryWriter` plus `SerializeBin`; payload only, no bunch or packet headers). Compiled with Live Coding (`Success`). Measured, 1000 cm wall: S1 one event of 80 bytes (first hit only; the two repeats changed nothing), S2 one event of 84 bytes, S3 six events of 32 to 48 bytes (about 240 total), snapshot 178 bytes. 5000 cm wall, S2: event 88 bytes, snapshot 667 bytes. Hashes matched on the 5000 cm wall too. Events are sent to every client, so cost is event size times clients. Rough extrapolation, not measured: snapshot grows about linearly with piece count, so a 100k-piece structure would need hundreds of KB, which needs bit packing or chunking before it is a late-join property. Also seen: S3 forms a group (2 nodes) with `cut=0`, so groups here come from destroyed pieces, not cut edges; the design says groups form when connections are cut even if no piece dies, and this scenario does not exercise that.

**Follow-up run (same day):** typed `NetEmulation.PktLag 150` and `NetEmulation.PktLoss 5` into the Cmd box (session only, nothing saved) and ran S3: hashes matched about 1.2 s later. Not conclusive: the log only shows the values were set, not which PIE net drivers they applied to, and no dump could be taken inside the 150 ms window. Reliable multicast events are ordered by the engine, so loss mostly tests the engine, not the solver's gap handling (`Pending`). Settle and shaking cannot be tested yet: the spike has no group simulation, only model state.

## 2026-11-22 - M1 Spike B (session 2): built, tests pass, run meets criteria
**What changed:** no source changes. Ran `DemoCo.Destruction.SpikeB.Irregular` and `.Lattice` through `AutomationTestToolset` (both pass), ran `DemoCo.SpikeB.Run 1` by typing it into the editor's console box through `SlateInspectorToolset`, read `Saved/SpikeB/report.txt`, set the viewport camera on the two walls. Docs updated: `DECISIONS.md` (Baker result), `PROJECT_STATE.md`, `NEXT_STEPS.md`.

**Why:** Spike B decides irregular cells versus the lattice. Irregular: 28 leaves, 0.76 to 1.26 m, 100% in range, 20/20 seeds pass invariants, bake 0.2 ms. Lattice is similar and tighter. Aim offset p50 is about 0.4 m for both and p95 0.6 to 0.7 m, so the 0.5 m cap cannot be a hard limit with 1 m cells. Verdict proposed: irregular default, lattice fallback, pending your look. Skipped as requested: budgets, stat checks, optimisation.

**New Unreal concepts:**
- *Driving console commands over MCP:* no direct console tool exists in the toolsets, so the Slate toolset types into the Output Log's Cmd box.
- *Viewport capture size:* `CaptureViewport` returned over 1 MB and was rejected; the camera is set instead and you look at it.

## 2026-11-19 - M1 Spike B (session 1): baker code written, awaiting first build
**What changed:** on `feature/m1-spike-b`, added the editor-only module `DemoCoEditor` (`Source/DemoCoEditor/`: `DemoCoEditor.Build.cs`, `DemoCoEditor.cpp`, `Spikes/SpikeBBaker.h/.cpp`, `SpikeBConsole.cpp`, `SpikeBTests.cpp`), registered it in `DemoCo.uproject` (type Editor) and `DemoCoEditor.Target.cs` (you approved both). Nothing built or run yet.

**Why:** a probe showed Dataflow can be driven through MCP (Voronoi, cutters, proximity nodes exist) but leaf sizes, adjacency and aim offset cannot be measured from it without more C++. You chose a custom baker. It is pure 2D C++ (no UObject): Voronoi cells clipped inside parent cells per level (nominal 8/4/2/1 m), jittered seeds with 2 Lloyd passes, adjacency from shared edge length, plus the lattice fallback (1 m, vertices jittered 0.15 m). `DemoCo.SpikeB.Run [Seed [X Y Z]]` logs metrics (also `Saved/SpikeB/report.txt`) and draws both walls with debug lines. Automation tests `DemoCo.Destruction.SpikeB.Irregular` and `.Lattice` check area sum, convexity, containment, adjacency symmetry and connectivity over 20 seeds.

**New Unreal concepts:**
- *Editor module:* a module of type `Editor` is only compiled and loaded in editor builds, so editor-only code (baker, validation) stays out of the shipped game.
- *Module registration:* a new module needs an entry in `.uproject` plus `ExtraModuleNames` in the target; it is not a Live Coding change.
- *Console commands:* `FAutoConsoleCommand` registers a command when the module's DLL loads.
- *Persistent debug lines:* `DrawDebugLine` with `bPersistentLines = true` stays until `FlushPersistentDebugLines`.

## 2026-11-19 - M1 Spike C: rendering and cost at scale
**What changed:** on `feature/m1`, added `Source/DemoCo/Destruction/Spikes/SpikeCConsole.cpp` (throwaway console commands `Spike.Spawn/Hide/Churn/Proxies/Kick/Sample/Clear`) and added `RenderCore` and `RHI` to `DemoCo.Build.cs` for thread timings. Docs updated: `DECISIONS.md`, `PROJECT_STATE.md`, `NEXT_STEPS.md`. No config, plugin or asset changes. CVars were changed only inside one PIE session.

**Why:** before writing the solver we needed to know whether about 100k pieces can be drawn and broken at an acceptable cost. Results (RX 6750 XT, R5 3600, PIE in editor, 10 s per run, single runs):
- Empty level: 25.0 ms avg (game 11.9, GPU 10.4). 100k intact instances in 100 chunks: 25.9 ms (game 12.2, GPU 11.2), so holding 100k pieces costs about 1 ms.
- Hiding 1000 instances per second, one 100k component: 131 ms. Same, 100 chunks of 1000: 45.5 ms. Still about 20 ms over intact; cause not proven (suspect `MarkRenderStateDirty` per chunk).
- Lumen, SSR and virtual shadow maps off (CVars, session only): empty 19.7 ms (GPU 8.8), intact 21.3 ms, churn 41.6 ms. Saves about 5 ms frame and 1.6 ms GPU.
- 50 and 200 awake simulating proxies added under 1 ms, but GPU time dominates the frame so this is only a hint.

**Limits:** PIE ran several net drivers, so the empty-level game thread (about 12 ms) is mostly PIE overhead, not the template config. The `render` thread counter logged 0 and is unusable. Frame time is longer than both game and GPU time, so the limiting factor is unknown. Numbers are from your machine, not a minimum-spec PC.

**New Unreal concepts:**
- *Instanced static mesh (ISM) chunks:* one component draws many copies of a mesh; splitting into chunks means a change only refreshes one chunk's data.
- *Render state dirty:* marking a component dirty makes the engine rebuild its render proxy, which is costly when done every frame.
- *Console variables (CVars):* runtime switches such as `r.Shadow.Virtual.Enable`; set in the console they last only for that session and do not touch `.ini` files.
- *Game, render and GPU time:* a frame is limited by the slowest of the three; logging each shows which one to optimise.

## 2026-11-18 - Fracture pattern revised: irregular cells, aim offset accepted
**What changed:** docs only. `DECISIONS.md`, `ARCHITECTURE.md`, `DEV_WORKFLOW_MCP.md` (version 3, also fixed a stale section reference), `NEXT_STEPS.md`, `PROJECT_STATE.md`. No source, config or asset changes.

**Why:** you said some offset between the aim point and the broken piece is fine, like The Finals. That removes the main reason the strict 1 m lattice was chosen. The design now uses irregular baked cells with leaves of about 1 m, and the baker stores which cells touch. This drops the power-of-two partition and the remainder rule. The lattice stays as the fallback if Spike B cannot bake the new pattern from editor code. Replication, hash and group rules are unchanged because they use node IDs and cut edges.

**New Unreal concepts:**
- *Voronoi fracture:* split a mesh into cells around seed points, so each cell is irregular. Unreal's Fracture mode and Geometry Script can do this.
- *Adjacency:* a list of which pieces touch which. The solver builds the connectivity graph from it, instead of assuming a grid.

## 2026-11-18 - Design review: replication model, fracture pattern, milestone changes
**What changed:** docs only. Rewrote `DECISIONS.md` and `ARCHITECTURE.md`; updated `DEV_WORKFLOW_MCP.md` (version 2: modules, testing, deferred toolset, approval note, milestones, appendix), `PROJECT_STATE.md`, `NEXT_STEPS.md`, `SETUP_NOTES.md`. No source, config or asset changes.

**Why:** a review of the docs against your answers and the repo found gaps. Replicated state needed cut-edge bits, because groups form when connections are cut even if no piece dies. Detached groups needed a replication rule (one transform per group, only while awake, with settle and deadband rules). Intact buildings needed a rendering plan, since about 100k pieces cannot be components. The fracture pattern needed a lattice rule so leaves are exactly 1 m. The repo also had a prototype vault that the docs did not mention, and rendering config that contradicts the 60 fps target.

**New Unreal concepts:**
- *Dormancy:* an actor that is not changing can be marked dormant so replication skips it. Structures use it between break events.
- *Deadband and quantization:* send a transform only if it changed enough, and store it with fewer bits. Both cut bandwidth for objects that jitter.
- *Client prediction in CharacterMovement:* the client moves first and the server confirms. Server-only `LaunchCharacter` skips the prediction, so remote clients get corrected (rubber-banding). Root motion sources and custom movement modes are the prediction-friendly options.
- *Instanced static mesh:* many copies of one mesh drawn as one component. Individual instances can be hidden, which is the candidate way to show a building that breaks into pieces.

## 2026-11-18 - M0 session 4: Live Coding compile passes, cleanup planned
**What changed:** on `feature/m0-setup`, changed one log string in `DemoCoGameMode.cpp`, compiled it through `LiveCodingToolset.CompileLiveCoding` (`Success`), reverted the string and compiled again (`Success`). Source is unchanged at the end. Updated `SETUP_NOTES.md` (item 3 now PASS, new quirks), `PROJECT_STATE.md` and `NEXT_STEPS.md`. Checked what depends on the old `Destruction_structure` script and wrote a cleanup plan; nothing was deleted yet.

**Why:** Day-0 item 3 needed a real compile, not `NoChanges`. The first two attempts returned `NoChanges` because `DemoCo.dll` had not been loaded by the editor, so Live Coding ignored the edit. A Visual Studio build fixed it. The old script cannot be removed in one step: a Blueprint derives from it and a level actor uses that Blueprint.

**New Unreal concepts:**
- *Live Coding patch:* a changed function body is compiled into a small patch DLL (`UnrealEditor-DemoCo.patch_N`) that is loaded into the running editor. It only works for a module whose normal DLL the editor already loaded.
- *External actors (One File Per Actor):* each actor in a level is saved as its own file under `Content/__ExternalActors__/`, so a placed actor shows up as an asset referencer of its Blueprint.
- *Blueprint parent class:* a Blueprint inherits from a C++ class; removing the C++ class leaves the Blueprint broken, so Blueprint and level instances go first.

## 2026-11-18 - M0 session 3: Live Coding toolset, log reading, PIE
**What changed:** confirmed `LiveCodingToolset` loads and `CompileLiveCoding` returns `NoChanges` on a clean build; read the Output Log through `LogsToolset`; started and stopped PIE (listen server plus 1 client) through `EditorAppToolset`; updated `SETUP_NOTES.md`, `PROJECT_STATE.md`, `NEXT_STEPS.md`. No source, config or asset changes.

**Why:** Day-0 items 3 and 6 needed real calls. The trivial-change compile is deferred because the repo is on `main` and the approval rules only allow source edits on a feature branch.

**New Unreal concepts:**
- *Listen server PIE:* one editor process hosts the match and also runs a local client; extra clients connect to it over loopback (port 17777 in the log).
- *Log categories:* `LogLiveCoding`, `LogNet` and `PIE` let you filter the Output Log to one subsystem.

## 2026-11-18 - M0 session 2: file access and Live Coding check
**What changed:** verified filesystem connector access (Day-0 item 5 passes); found why `LiveCodingToolset` is missing; added `NEXT_STEPS.md` (plan plus Claude Desktop prompt); updated `PROJECT_STATE.md`, `SETUP_NOTES.md`, `README.md`. No C++, config or plugin changes.

**Why:** enabling Live Coding in the editor was not enough. MCP exposes `LiveCodingToolset` only when the plugin of the same name is enabled, and it is disabled. Enabling plugins needs your approval (section 10) and an editor restart.

**New Unreal concepts:**
- *Plugin vs editor setting:* Live Coding the feature is an editor preference; the MCP tool wrapper is a separate plugin.
- *Plugin enable timing:* `SetPluginEnabled` edits project config and takes effect on the next editor restart.

## 2026-11-18 - M0 session 1: Day-0 checks and docs skeleton
**What changed:** ran Day-0 items 1, 2 and 4 through MCP; recorded results in `SETUP_NOTES.md`; created `README.md`, `DECISIONS.md`, `ARCHITECTURE.md`, `SETUP_NOTES.md`, `PROGRESS.md`; updated `PROJECT_STATE.md`. No C++ or assets were touched.

**Why:** M0 is done only when the workflow's assumptions are verified. Item 3 (Live Coding via MCP) fell back to manual compile because the toolset is not exposed.

**New Unreal concepts:**
- *Automation tests:* engine test framework. `DiscoverTests` loads the list, then tests run by full path (for example `System.Core.Math.FColor.Smoke Test`).
- *Toolsets:* groups of AI-callable functions registered with `ToolsetRegistry`; reached through `list_toolsets`, `describe_toolset`, `call_tool`.
- *Live Coding:* recompiles C++ function bodies while the editor runs. Class/property changes still need a full rebuild.
