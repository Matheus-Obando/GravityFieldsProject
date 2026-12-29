# CLAUDE.md

This file guides Claude Code (claude.ai/code) when working in this repository.

## Project

**GravityFields** is an Unreal Engine 5 C++ plugin for planetary gravity: characters, projectiles and physics bodies follow vector gravity fields (sphere, box, cylinder, disk, torus, directional, spline) instead of the world's Z gravity. It is meant to be distributed for others to use, so keep it generic and self-contained.

- Engine: **UE 5.8**.
- One runtime module: `GravityFields` (`Source/GravityFields`).
- This repository is the plugin root (`GravityFields.uplugin` at the top level). Users install it by cloning or adding it as a submodule under their project's `Plugins/GravityFields`.

## Development setup

The plugin has no `.uproject` of its own. It is developed inside a host project that includes this repository as a git submodule at `Plugins/GravityFields`. The current host is [**GravityProject**](https://github.com/Matheus-Obando/GravityProject), which also holds the test levels and test Blueprints.

- Build and test through the host project (its own CLAUDE.md has the commands). Verify changes in PIE. There are no automated tests.
- To check that the plugin compiles on its own, without the host's code, package it to a folder outside the repository. Run this from the plugin root (the folder that holds `GravityFields.uplugin`). It uses the Epic Games Launcher's default engine folder: change it if UE 5.8 is installed elsewhere.

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="$PWD\GravityFields.uplugin" -Package="$env:TEMP\GravityFieldsPackage" -TargetPlatforms=Win64 -Rocket
```

## Rules

- Never depend on a host project: no game modules, no `/Game/` assets, no host config. Only engine modules are allowed in `GravityFields.Build.cs`. A module from an engine plugin (for example `EnhancedInput`) must also be listed under `Plugins` in `GravityFields.uplugin`.
- Every class uses the `GF` prefix and the `GRAVITYFIELDS_API` macro.
- Public headers go in `Source/GravityFields/Public/` and implementations in `Private/`, mirroring the subfolders (for example `Fields/`). Includes are relative to `Public/`, for example `"Fields/GFGravityField.h"`.
- Keep it Blueprint-friendly: tunables are `EditAnywhere` with a `Category`, and extension points are `BlueprintNativeEvent`.
- Use `TObjectPtr<>` for `UPROPERTY` object pointers, and forward-declare in headers.
- Gravity strength is in UE units (cm/s²). The default comes from World Settings (980).
- Renaming or moving a `UCLASS` or `UPROPERTY` that assets may reference needs a `[CoreRedirects]` entry in the plugin's own `Config/DefaultGravityFields.ini` (create it when needed), never in a host project's config. Remove the redirect once the assets that use the old name are resaved.

## Code standards

- **No unreadable abbreviations.** Names must say what they hold: `Center`, not `C`; `DirectionalVector`, not `DV`; `ControlledPawn`, not `P`; `DeltaRotation`, not `DeltaRot`. Loop counters (`Index`) and standard math terms that read as words (`Up`, `Forward`, `Normal`) are fine. Engine identifiers keep their engine names.
- **No new namespaces without the developer's consent.** Put helpers in the class as private (or protected) member functions, and constants as `static constexpr` class members. Ask before adding a namespace.
- **English only.** Code, comments, class, function and variable names, `UPROPERTY`/`UFUNCTION` metadata (`Category`, `DisplayName`, `ToolTip`), log messages, config, asset names, Blueprint variables and node comments, and documentation (README included) are written in English.
- **Tooltips on everything a designer sees.** The plugin aims to be simple to use and to keep its complexity out of the editor. Every `UPROPERTY` and `UFUNCTION` exposed to the editor or to Blueprints (`EditAnywhere`, `VisibleAnywhere`, `VisibleInstanceOnly`, `BlueprintReadWrite`/`ReadOnly`, `BlueprintCallable`, `BlueprintPure`, `BlueprintNativeEvent`, `BlueprintAssignable`, `CallInEditor`), every field of a Data Asset, and every `UENUM` value and `USTRUCT` field shown in the editor gets a `/** */` comment, which becomes its tooltip. Write it for a designer: say in plain words what the setting does and when to change it, and give units (cm, cm/s², degrees, degrees per second) and what 0 or an empty value means. Keep implementation details out of the tooltip; put them in a `//` comment in the `.cpp` instead. Blueprint function parameters are described with `@param` lines, and return values with `@return`. Variables and functions in the plugin's Blueprints and Data Assets get a Description too.
- **No references to third-party games.** Do not name commercial games, their studios, characters, items or franchises anywhere in the plugin: code, comments, docs, README, commit messages, tags, asset names and asset import source paths. The plugin is meant for public distribution. Describe features with generic terms, such as "planetary gravity" or "spherical worlds".

## Content

The plugin ships content (`CanContainContent: true`). `Content/` is mounted as `/GravityFields/`; in the editor, enable "Show Plugin Content" in the Content Browser settings to see it.

- Layout: `Content/Blueprints/Fields/` holds the ready-to-place gravity field presets (`BP_<Type>GravityField`): Blueprint children of `AGFGravityField` whose volume, reference and solver are set in the Blueprint, so designers can change them. Other plugin assets get a folder by kind next to it (for example `Blueprints/Libraries/`, `Data/` for Data Assets, `Cameras/` for camera rigs). Demo or example maps and their assets go in `Content/Examples/`.
- Character template: a ready-to-play character that a project can use as it is, inherit from or duplicate.
  - `Content/Blueprints/Characters/`: `BP_GravityCharacter` (child of `AGFThirdPersonCharacter`, with its mesh, animation Blueprint, input actions and mapping contexts set), `BP_GravityPlayerController` (child of `AGFPlayerController`) and `BP_GravityGameMode`, which uses both. The character and the controller name the Enhanced Input classes themselves (`OverrideInputComponentClass`, `OverridePlayerInputClass`), so the template also works in a project whose default input classes are not set.
  - `Content/Characters/Mannequin/`: the engine's third person mannequin, the body of the template (`Meshes`, `Materials`, `Textures`, `Animations`). `ABP_GravityCharacter` is a child of `UGFCharacterAnimInstance` and reads its variables directly, with no event graph.
  - `Content/Input/`: the input actions (`Actions/IA_*`) and mapping contexts (`IMC_Default`, `IMC_MouseLook`) of the template.
  - The mannequin and the input assets are engine sample content, which may be shipped with the plugin. List any other sample content you add in `THIRD_PARTY_NOTICES.md`, and copy it only from the engine's `Templates` or `Samples` folders: content in `Engine/Content` is referenced through `/Engine/`, never copied, and marketplace content has another license.
  - Keep the template small (about 27 MB, almost all of it the mannequin): only the assets the character uses. The mesh has no default Control Rig, and no asset points to the second mannequin mesh or its textures.
- Naming: type prefix + descriptive English name (`BP_`, `DA_`, `M_`, `SM_`...).
- Plugin assets may only reference `/Engine/` or `/GravityFields/` assets, never `/Game/` or another project's content. Check with the Reference Viewer.
- Test-only assets stay in the host project.
- `.uasset`/`.umap` files are binary: never edit them as text. Move or rename them only in the editor's Content Browser, never through the file system, and run "Fix Up Redirectors" afterwards. No redirectors are committed in the plugin.
- `Config/FilterPlugin.ini` lists the extra files packaged with the plugin (`README.md`, `THIRD_PARTY_NOTICES.md`, and `LICENSE` once it exists).

## Architecture

The plugin mirrors the engine's movement hierarchy and shares gravity logic by composition: the CMC, PMC and physics component each resolve gravity through `UGFGravitySubsystem::SampleFieldGravity`.

### Gravity resolution
- **`UGFGravitySubsystem`** (`UWorldSubsystem`): fields register on BeginPlay. `SampleGravityAtLocation(Location)` returns an `FGFGravitySample` (`Direction`, `Strength` in cm/s², `Field`) from the fields that apply there, or the World Settings gravity when no field applies.
  - Priority and blending live in the static `SampleFields(SortedFields, Location, Out, OutContributions)`, which the subsystem runs on its registered `Fields` and the Gravity Debug Box on the fields it gathers in the editor. The highest `Priority` that applies wins, and the fields of that priority are blended. Lists are sorted with `SortFields` (priority descending, then name), so sampling stops at the first lower priority and every machine sums in the same order. Priority has no runtime setter, so the order stays valid.
    - Direction = normalize(Σ weight · direction), divided by the total weight first because weights get very small far away. Directions that cancel out keep the dominant field's direction.
    - Strength = Σ weight · strength / Σ weight. `Field` = the dominant contributor (largest weight). A single contributor, or contributors that all weigh 0, give the dominant sample unchanged.
    - The weight comes from the field (`AGFGravityField::CalculateBlendWeight`), see below.
  - `UGFGravitySubsystem::SampleFieldGravity(World, Location, OverrideField, KeptGravity, Out)` (static): first the override field, sampled even outside its volume, then the kept gravity when it applies, then the fields at the location. Every gravity-aware component resolves gravity through it, so they all agree.
  - Gravity is pulled by location: movement components query the subsystem, and fields never push into actors. The result depends only on position and on the kept gravity, so it is deterministic on client and server.
- **Kept gravity** (`FGFKeptGravity`, `GFGravityTypes.h`): the gravity an object keeps after leaving a field. The state lives in each gravity-aware component, never in the field.
  - The field decides with `GravityAfterLeaving` (`EGFGravityAfterLeaving`): `Keep`, `Release`, `KeepPrevious`, or `UseProjectDefault` (the default), which follows `UGFGravitySettings::bKeepLastGravityOutsideFields` (Project Settings > Plugins > Gravity Fields, off by default).
  - `Keep` remembers the field's `Priority`: the kept gravity also wins over fields of a lower priority, and a field of the same or a higher priority replaces it. The project default only keeps gravity outside every field.
  - `KeepPrevious` is for a field the object only passes through: following it leaves the kept gravity untouched, so what was kept before applies again on leaving. With nothing kept it equals `Release`. While inside, the kept gravity waits and `IsKeepingGravity` is false.
  - `Follow(Sample)` updates it after each sample, and sampling the same location again gives the same result, so combined and replayed moves need no custom saved move.
  - What is kept is the last direction and strength (constant, not recalculated from the field). `FGFGravitySample::bKept` marks such a sample, and its `Field` is still the field that was left.
  - Setup for walls reached only through a ramp, inside a field that covers the whole room: room field at Priority 0 with `Release`, ramp field at Priority 2 with `KeepPrevious`, and a small Directional field at Priority 1 with `Keep` past each end of the ramp, overlapping it. At an end that meets the room's own floor, that small field uses `Release`: without it, the wall's gravity would come back there. Leaving through the ramp's end keeps the new surface's gravity; leaving by its side goes back to the last surface. With `Release` on the ramp, leaving by its side falls to the room's floor instead.
- **`AGFGravityField`** (the only field actor; not abstract): puts together a gravity shape and an optional volume, which are added in Blueprints, never as native subobjects, so designers can swap them.
  - **Gravity shape** (which way gravity pulls, `Shapes/`): a component that implements the native interface `IGFGravityShape`. `CalculateShapeGravity(Location, FGFGravityShapeResult&)` gives the unit pull direction and the signed distance to the shape's surface (negative inside; filled in even when it returns false for an undefined direction). `HasSurface` and `GetReachBounds(Reach)` serve the influence. Shapes must be pure functions of the location and of the component's own state: no time, randomness or stored state. `GravityShapeComponent` picks it; empty means the first one. Shapes are C++ only, for speed. Types:
    - `UGFSphereGravityShapeComponent` (`USphereComponent`): pulls to the center. The sphere covers the planet and the space where its gravity applies; the radius does not change the direction (0 = a point).
    - `UGFBoxGravityShapeComponent` (`UBoxComponent`): pulls to its core, a box with rounded edges for gravity (`EdgeRoundness` 0 to 1, a fraction of the smallest half-size, default 0.5, 1 = sphere-like). Straight down over the middle of a face, radial near edges and corners, through the nearest face deep inside. The box covers the walkable mesh: outside the inner box the direction does not depend on where the surface is, so a larger box gives the same gravity. Keep the rounding at least as wide as the gap between box and mesh, or objects near a mesh edge are pulled sideways before it.
    - `UGFCylinderGravityShapeComponent` (custom `UShapeComponent`; the engine has no cylinder shape): pulls to its core, a cylinder along its local Z with a rounded rim for gravity (`EdgeRoundness` 0 to 1, a fraction of min(radius, half height), default 0.5; 1 = sphere-like when squat, capsule-like when tall). Towards the axis on the round side, straight down on the flat ends, radial around the rim, through the nearest surface deep inside (undefined only on the axis when the side is nearer). Same covering rule as the box. Cuts, which return false like the disk's: `bTopEndGravity` / `bBottomEndGravity` off = an open end (that rim is not rounded, deep inside the open end is not a surface so gravity keeps pointing at the axis, nothing past its end plane); `SectorAngle` (degrees, default 360) = a slice centered on local X. `SignedDistance` is the distance to the whole finite cylinder (a rectangle with per-end rounded corners in the plane through the axis), so the area of effect keeps the cylinder's shape and ends at an open end; with both ends closed it equals the inner-cylinder distance. Inverted, a 90° slice with both ends open and X on the curve's bisector is a curved floor-to-wall corner, with a Priority above the floor's and wall's fields. Size: `CylinderRadius` × min(|scale X|, |scale Y|), `CylinderHalfHeight` × |scale Z| (`GetScaledSize`), changed at runtime with `SetCylinderSize`. It implements what `UShapeComponent` leaves to subclasses: `CalcBounds`, a scene proxy (end rims over the slice, side lines, spokes across each end that pulls, a slice's cut faces and axis; view relevance like the engine shapes, scale read from the render transform), and `UpdateBodySetup`/`GetBodySetup`, which give no body setup, so it never collides, even with collision turned on. As a volume (`GetDepthInside`) it is always the whole sharp cylinder.
    - `UGFDiskGravityShapeComponent` (custom `UShapeComponent`, built like the cylinder): pulls to the closest point of a flat disk across its local Z, of `DiskRadius` (the platform's radius): straight at the disk over it, at the rim past its edge (continuous at the edge). `Thickness` (cm, default 0) only moves the surface out by half of it, so `SignedDistance`, `Reach` and blending measure from the platform's faces (a disk grown by Thickness/2 = a Cylinder with `EdgeRoundness` 1). Cuts, which return false so other fields (even of lower priority) answer: `bBothSides` off = nothing below the disk's middle; `bEdgeGravity` off = nothing past the radius; `SectorAngle` (degrees, default 360) = a slice centered on local X, nothing outside it at any height. The distance ignores the cuts, so the area of effect keeps the whole disk's shape. On the disk itself it pulls down, as from above. It has no inside, so its field needs a `Reach` or a volume; it is not meant as a volume (bounds fallback). Size scales like the cylinder (`GetScaledSize`, `SetDiskSize`). Outline: faces (one circle when flat), slice edges, arrows on the sides that pull.
    - `UGFTorusGravityShapeComponent` (custom `UShapeComponent`, built like the disk): pulls to the closest point of its core, a flat band around local Z from `TorusRadius − RingWidth/2` to `TorusRadius + RingWidth/2` (`RingWidth` 0 = a circle, for a donut). Straight at the band over it, at the inner edge in the hole, at the outer edge past it (continuous). `TubeRadius` is the core-to-surface distance (tube radius of a donut, half the thickness of a flat ring), so a torus that covers a donut planet is its own area of effect, like the cube. Cuts, which return false: `bBothSides`, `bInnerEdgeGravity` (the hole; the inner half of a donut's tube), `bOuterEdgeGravity`, and `SectorAngle` (centered on local X, for arches). Undefined only in the middle of the hole. Sizes: radius and width × min(|scale X|, |scale Y|), tube × |scale Z|. Outline: circles around the axis and four cross-sections.
    - `UGFSplineGravityShapeComponent` (`USplineComponent`): pulls to the nearest point of the curve. The curve has no thickness, so its field needs a `Reach` (a tube) or a volume. A swept cross-section was considered and left out by the developer.
    - `UGFDirectionGravityShapeComponent` (`UArrowComponent`): one fixed direction. It has no surface, so its field needs a volume and `Reach` does not apply to it.
  - **Influence** (where the field applies), decided in `UsesShapeRange`:
    - Without a volume: inside the gravity shape, grown by `Reach` (cm beyond the surface; inside always counts). With `Reach` 0, only inside the shape, so a closed shape that covers its object is its own area of effect.
    - With a volume: inside the volume, and also within `Reach` of the shape when Reach is set. Picking the gravity shape itself as the volume is allowed and gives exactly its inside (Reach then does nothing, and validation says so).
    - A field whose shape has no surface (arrow) and no volume applies nowhere.
    - Volume: an optional Sphere, Box or Capsule Collision component, or a Cylinder Gravity Shape (exact sharp-cylinder depth through `GetDepthInside`; rounding only bends gravity, like the box). `VolumeComponent` picks it; empty means the first shape component that is not a gravity shape, so a cylinder that is the volume of another gravity shape must be picked, and so must that other shape. `OnConstruction` makes it geometry only (`NoCollision`, no overlap events). The point-in-volume tests are exact.
    - `GetInfluenceBounds` is the overlap of the volume's bounds and the shape's reach bounds: the subsystem's cheap first test.
    - `FitVolumeToShape` (editor button) wraps a sphere, box, capsule or cylinder volume around the shape, plus `FitVolumePadding` or `Reach`, whichever is larger. It does nothing when the shape is itself the volume.
  - Sampling: `SampleGravityInInfluence` (used by the subsystem) tests the volume first, then calculates the shape once for the direction, its range and the blend weight. `SampleGravity` (used for the override field) skips the influence test and the weight. A Blueprint override of `GetGravityDirectionAt` replaces the shape's direction; the volume and the shape's range still decide where the field applies.
  - Blending (`Gravity Field|Blending`), for fields of equal priority:
    - Weight = `BlendWeight` / max(SurfaceDistance, `MinBlendDistance` 10 cm)², like the pull of a body. SurfaceDistance = max(SignedDistance + `SurfaceInset`, 0): the distance to the walkable ground, which lies `SurfaceInset` cm inside the covering shape (a sphere that covers a planet and its atmosphere: sphere radius − planet radius). Measuring from the covering surface or the center would weigh planets of different sizes wrongly.
    - Shapes without a surface (arrow) and Blueprint fields without a shape count as `DirectionBlendDistance` (1000 cm) away.
    - `BlendFadeDistance` (cm, default 500, 0 = off) multiplies the weight by a SmoothStep of the distance to the edge of the area of effect (depth inside the volume, and/or `Reach − SignedDistance`). The weight then starts at 0 on the edge, so entering or leaving a field while a neighbor of the same priority applies turns gravity gradually. Without it the weight jumps at the edge, and with `SurfaceInset` 0 a covering shape has its largest weight right on its edge. Entering a higher priority, or leaving every field, still switches at once: that is smoothed on the movement side (`MaxGravityRotationRate`), or avoided with kept gravity (`GravityAfterLeaving`).
    - `GetDepthInsideVolume` gives the depth for sphere, box, capsule and cylinder volumes (bounds for other shapes); `IsPointInsideVolume` is depth ≥ 0.
  - Debug (`Gravity Field|Debug`): `DebugColor` with `bOverrideDebugColor`; otherwise `GetDebugColor` picks a distinct color from the field's name, stable across sessions and in PIE.
    - `bShowDebugArrows` (default off) draws this field's own gravity, in its color, only where it applies (`SampleGravityInInfluence`, so the arrows also outline its area of effect). Other fields, priority, blending and `bEnabled` are ignored: the Gravity Debug Box shows the combined result. `DebugArrowSpacing` (cm, default 200), `DebugArrowLength` (0 = 75% of the spacing), `bShowDebugArrowsDuringPlay`, and the read-only `DebugArrowStatus`. All editor-only data.
    - The grid covers `GetInfluenceBox(Frame)`: the volume and shape reach bounds computed in the root's unscaled frame (`CalcBounds` with the relative transform), so a turned field gets a tight box.
    - Drawn by `DebugArrowDrawing`, an editor-only default subobject (`CreateEditorOnlyDefaultSubobject`) attached to the root with absolute scale. Arrows are kept in its space, so they follow the field when it moves or turns (in the editor and in PIE) without recalculation. It recalculates on the field's own finished changes (`AffectsDebugArrows`: the field or one of its components; a move end too, since scaling changes the shapes) and, in PIE, once after BeginPlay.
  - `bDirectionImplementedInBlueprint` is set in `RefreshCachedParts`, so it is known in the editor too (construction), not only at play.
  - `IsDataValid` (placed fields only, not class defaults) warns about a missing gravity shape, a field where nothing decides the area of effect, Reach on a shape without a surface, and Reach on a shape that is also the volume.
  - Common properties: `Priority` (higher replaces lower; equal is blended), `GravityAfterLeaving` (see Kept gravity), `bEnabled`, `bInvertGravityDirection`, and an optional `GravityStrength` override.
  - View (`Gravity Field|View`): `ViewAlignment` controls how `AGFPlayerController`'s camera up responds inside the field.
    - `FollowGravity` (default): the camera up follows the field's gravity.
    - `KeepCurrent`: the camera keeps its previous up. Use it for side-scrolling Up↔Down flips, where the camera must not turn.
    - `Fixed`: the camera up is `FixedViewUp`, in world space.
    - `GetViewGravityDirection` is a `BlueprintNativeEvent`, so Blueprints can customize it.
  - Fields do not tick.
- Presets (`Content/Blueprints/Fields/`), all Blueprints of `AGFGravityField`:
  - `BP_SphereGravityField`: Sphere Collision volume, Sphere Gravity Shape at its center (planet). Inverted, it suits hollow spheres.
  - `BP_CubeGravityField`: a Box Gravity Shape that covers the cube and is its own area of effect, with no separate volume: gravity is straight down over the middle of each face and turns radially, like on a sphere, near edges and corners (`EdgeRoundness` on the shape).
  - `BP_CylinderGravityField`: like the cube preset, a Cylinder Gravity Shape that covers the cylinder and is its own area of effect.
  - `BP_DiskGravityField`: a Disk Gravity Shape and no volume. The preset keeps `Reach` 0, so each placed field needs its own `Reach` for the space around the platform (measured to the character's capsule center, so at least its half height).
  - `BP_TorusGravityField`: like the cube preset, a Torus Gravity Shape that covers the donut and is its own area of effect.
  - `BP_DirectionalGravityField`: Box Collision volume, Direction Gravity Shape (arrow).
  - `BP_SplineGravityField`: Box Collision volume, Spline Gravity Shape, optional `Reach` for a tube around the curve.
  - The gravity references and solvers were replaced by gravity shapes. The presets and the host's placed fields were resaved, so no redirect is kept for them.
  - The native presets (`AGFSphereGravityField`, `AGFBoxGravityField`, `AGFDirectionalGravityField`, `AGFSplineGravityField`) were removed. The preset Blueprints were resaved as children of `AGFGravityField`, so no redirect is kept for them.

### Debug (`Debug/`)
- **`AGFGravityDebugBox`** ("Gravity Debug Box"): an actor with a `UBoxComponent` (`DebugArea`) that draws the gravity on a grid inside the box, in the editor and, with `bShowDuringPlay`, in PIE.
  - Arrows point along the gravity, centered on each grid point, colored by the blended fields' `GetDebugColor` mixed by weight (`SampleFields`' contributions); silver where no field applies (`bShowWorldGravity`).
  - Density: `ArrowSpacing` (cm, default 200), the gap between arrows along each box axis (the developer chose spacing over a fixed count per axis, which hid what a resize did). A larger box draws more arrows; a box thinner than the spacing gives one slice through its middle. `ArrowLength` (cm, 0 = 75% of the spacing). Past `UGFGravityDebugDrawComponent::MaxGridPoints` (20000) nothing is drawn, the box outline turns red and the read-only `ArrowStatus` says why; the spacing is never changed behind the designer's back.
  - The box size is read as `GetScaledBoxExtent().GetAbs()`: a scale drag through zero made the extent negative, which gave negative counts and crashed `TArray::Reserve` before this.
  - Editor-only actor (`bIsEditorOnlyActor`, left out of cooked builds) that stays in PIE (`IsEditorOnlyLoadedInPIE`, World Partition included).
  - Its `ArrowDrawing` uses an absolute transform at the world origin, so the arrows stay put while the box is dragged and are recalculated when the drag ends.
  - Updates (through the draw component, see below): with `bAutoRefresh` (default on), finished changes to itself and to gravity fields of its world (`AffectsArrows`). With `bAutoRefresh` off only `Refresh` recalculates. In play it refreshes once after BeginPlay, then every `PlayRefreshInterval` seconds if set. `Refresh` also covers changes it does not follow (for example a recompiled field Blueprint).
  - Fields are gathered with `TActorIterator`, because fields register with the subsystem only at play, filtered by influence bounds against the box, then sorted with `SortFields`.
- **`UGFGravityDebugDrawComponent`** (`UDebugDrawComponent`), shared by the box and the fields:
  - `DrawArrowGrid(GridToWorld, GridBox, Spacing, ArrowLength, SampleArrow)`: points `Spacing` apart along the grid's axes, as many as whole gaps fit (at least one per axis), centered in the box. The point count is checked in floating point against `MaxGridPoints` before anything is sampled. `DescribeArrows` gives the status line.
  - Arrows are kept in the component's space and drawn with the proxy's current `GetLocalToWorld` (its own `GetDynamicMeshElements` with `DrawDirectionalArrow`; the engine's arrow lines are world-space only), so they follow the component without recalculation. View relevance follows only the component's visibility (engine debug proxies usually wait for the Game show flag, off in editor viewports). Bounds are the arrows' box.
  - Refreshes: `RequestRefresh` coalesces to one per frame with a one-shot `FTSTicker` that survives unregistering (construction scripts re-register components), then calls the owner's `OnRefreshArrows`. In editor worlds it refreshes once when it first registers, then on finished changes the owner's `AffectsArrows` accepts: `FCoreUObjectDelegates::OnObjectPropertyChanged` (property edits and undo, skipping `Interactive` drag steps) and `GEngine`'s `OnActorMoved` (end of a drag, never `OnActorMoving`), `OnLevelActorAdded` and `OnLevelActorDeleted`. Fields know nothing about the box.

### Movement (`Movement/`)
- **`UGFCharacterMovementComponent : UCharacterMovementComponent`**:
  - It overrides `UpdateCharacterStateBeforeMovement` to sample the fields and call the engine's native `SetGravityDirection`. It overrides `GetGravityZ` to return the field strength. The engine applies gravity as `-GravityDirection * GetGravityZ()`.
  - Sampling runs inside the move, so it happens on the owning client, on the server and on saved-move replay.
  - Simulated proxies keep the direction replicated by `ACharacter` (`ReplicatedGravityDirection`). They only track the field and its strength.
  - Options:
    - `bUseGravityFields`
    - `MaxGravityRotationRate` (deg/s, 0 = instant)
    - `bAlignToGravity`: aligns the capsule up to gravity, keeping its facing. In the air it turns at `AirAlignmentRotationRate` (deg/s, default 540), so flips are smooth. On the ground it aligns instantly, because floor checks need an upright capsule.
    - `GravityFlipAxis`: the axis for near-180° flips. `Forward` rolls and keeps facing. `Right` somersaults, which turns within the screen plane in a side view.
    - With `bAlignToGravity`, `PhysicsRotation` is overridden to turn only yaw, around the capsule's own up, so it never fights the alignment.
    - `bRotateVelocityWithGravity` + `MaxVelocityRotationAngle`: while falling, turns velocity with gravity, so jumps follow the planet's curvature.
  - `SetGravityField`/`ClearGravityField` force an override field, which takes effect on the next move. Clearing it counts as leaving that field.
  - `IsKeepingGravity` tells whether the current gravity is kept, and `ReleaseKeptGravity` drops it. Call `ReleaseKeptGravity` when teleporting or respawning the character. `GetGravityField` returns the field that was left while its gravity is kept.
  - Server corrections carry the kept gravity (`FGFCharacterMoveResponseDataContainer`, restored in `ClientHandleMoveResponse`), because the client cannot work it out from its location. A subclass that needs its own response data must derive from that container.
  - `GetGravityRelativeMovementDirections(ViewRotation)` gives camera-relative input directions on the gravity plane.
  - Characters adopt it with `ObjectInitializer.SetDefaultSubobjectClass<UGFCharacterMovementComponent>(ACharacter::CharacterMovementComponentName)`.
- **`UGFProjectileMovementComponent : UProjectileMovementComponent`**:
  - It overrides `ComputeAcceleration`, because the engine hardcodes gravity on Z. Gravity is sampled at the projectile's current location on every call: the engine calls it at the start and end of each sub-step, so arcs bend towards planets and fast projectiles can orbit.
  - `GetGravityZ` returns the signed strength along the current direction. Sub-stepping stays on inside fields.
  - `bAlignRotationToGravity` (default on): with `bRotationFollowsVelocity`, rotation keeps its up on the gravity up. With `bRotationRemainsVertical`, that means upright relative to gravity. This is done in `MoveUpdatedComponentImpl`, which every move goes through, and once in `InitializeComponent`.
  - Same API as the CMC: `bUseGravityFields`, `SetGravityField`/`ClearGravityField`, `GetGravityField`, `IsKeepingGravity`, `ReleaseKeptGravity`.
  - `GetGravityAccelerationAt(Location)` serves trajectory prediction.
  - The world's `KillZ` still applies along world Z. Disable world bounds checks in World Settings for levels with planets below it.

### Physics (`Physics/`)
- **`UGFPhysicsGravityComponent`** (actor component, ticks in `TG_PrePhysics`): makes Chaos-simulated bodies fall along gravity fields.
  - Chaos always applies the world gravity on Z. Each frame, for every awake, dynamic body with gravity enabled, the component samples the fields at the body's center of mass. It adds `FieldGravity − WorldGravity` with `AddForce(..., bAllowSubstepping=true, bAccelChange=true)`, so the net pull is the field's on every sub-step.
  - Outside fields it adds nothing, so bodies behave as usual.
  - Sleeping bodies are skipped, because `AddForce` wakes a body. `bWakeOnGravityChange` wakes them when the gravity at the primitive's center of mass changes (a field toggled or moved).
  - Skeletal meshes get the gravity per body (ragdolls). Bodies with `bEnableGravity` off are respected.
  - `UpdatedPrimitive` defaults to the root primitive, or else the first primitive set to simulate physics. Change it with `SetUpdatedPrimitive`.
  - Options: `GravityScale` (field gravity only), `bUseGravityFields`, and the same override field and kept gravity functions as the CMC.
  - Limits: gravity is sampled on the game thread once per frame. Custom Chaos gravity groups and Geometry Collections are not handled.

### Player, character and helpers
- **`UGFGravityLibrary`** (`GFGravityLibrary.h`, Blueprint function library):
  - `GetWorldToGravityRotation`: the quaternion that makes the gravity direction point down.
  - `FindRotationBetweenDirections(From, To, FlipAxisHint)`: like `FindBetweenNormals`, but a near-180° flip turns around the hinted axis instead of an arbitrary one. Use it for every gravity-change rotation.
  - `GetGravityRelativeRotation` / `GetGravityWorldRotation`.
  - `GetGravityRelativeMovementDirections`: Right comes from the screen's right, not `Up × Forward`, so controls stay screen-relative when gravity is upside down relative to the camera.
  - `GetGravityAtLocation`.
  - Gravity-relative space is world space rotated so gravity points down: pitch and roll are then measured against the gravity plane.
- **`AGFPlayerController`** (`Player/`): overrides `UpdateRotation`. Look input and the camera manager's pitch limits are applied in gravity-relative space, and the result is a normal world-space control rotation that spring arms follow.
  - The view aligns to a "view gravity". It eases exponentially towards a target: the pawn's gravity (`APawn::GetGravityDirection`), adjusted by the field's `ViewAlignment`. The field is read from `UGFCharacterMovementComponent::GetGravityField`, or from the subsystem for other pawns.
  - `ViewGravityInterpSpeed`: default 6, 0 = instant. `ViewGravityRotationRate`: an optional deg/s cap.
  - Flips roll the camera around its forward, within the screen plane.
  - `bRotateViewWithGravity`: turns the view by the same step as the view gravity, so the camera keeps its angle to the ground.
  - `bLevelViewWithGravity`: relative roll = 0.
  - The world↔gravity rotation can jump when gravity points straight up, but each frame uses one rotation for both conversions, so the world result stays continuous.
- **`AGFCharacter`** (`Characters/`): an `ACharacter` that uses `UGFCharacterMovementComponent` and overrides `FaceRotation` to copy controller yaw/pitch/roll in gravity-relative space. The engine version copies world Euler angles, which breaks under custom gravity.
  - Body and feet: the capsule is the body and the only collider. `FootSphere` (`USphereComponent`, `NoCollision`, default radius 25 cm) sits at the bottom of the capsule; `UpdateFootSpherePlacement` keeps its lowest point on the capsule's lowest point (called in the constructor, `OnConstruction` and `PostInitializeComponents`; call it after resizing at runtime).
  - `UGFCharacterMovementComponent::FloorSweepTest` (with `bUseFootSphereForFloorChecks`, default on) sweeps that sphere instead of the capsule for floor checks. The sphere is never wider than the capsule shape the engine passes, its offset keeps the floor distance correct, and the hit's `Location`/`TraceStart`/`TraceEnd` are moved back to the capsule center, which perch and edge checks expect. It replaces `bUseFlatBaseForFloorChecks`. Movement sweeps (walls, ceilings, steps) still use the capsule, because the CMC only sweeps its root.
  - Why: a foot narrower than the body stops the capsule rim from standing on ledges and bumps, so footing follows the ground under the feet on irregular and spherical ground.
- **`AGFThirdPersonCharacter : AGFCharacter`** (`Characters/`): ready-to-play third person character. Capsule 42/96, foot sphere 30, the template's movement values, `CameraBoom` + `FollowCamera`. Enhanced Input: `DefaultMappingContexts` are added in `NotifyControllerChanged`, so it works with any player controller (use `AGFPlayerController` for gravity-relative look). `JumpAction`, `MoveAction`, `LookAction`, `MouseLookAction`; `DoMove` (gravity-relative directions), `DoLook`, `DoJumpStart`/`DoJumpEnd` are `BlueprintCallable` for UI or touch. Mesh, animation Blueprint and input assets are set in its Blueprint child (the plugin's is `BP_GravityCharacter`), so C++ holds no content references.
- **`UGFCharacterAnimInstance`** (`Animation/`): parent for animation Blueprints. `Velocity` is in gravity space (rotated by `GetWorldToGravityRotation`: X/Y along the ground, Z up against gravity), so logic written for world Z, such as `VSizeXY(Velocity)` or a `Velocity.Z` jump check, keeps working after reparenting. Also `GroundSpeed`, `VerticalSpeed`, `bIsFalling`, `bShouldMove` (`MinMovingSpeed`, default 3 cm/s) and `GravityDirection`. On reparent, Blueprint variables with the same name and type as these (`Character`, `MovementComponent`, `Velocity`) are merged into the parent's, and same-name variables of another type are renamed (for example `GroundSpeed` → `GroundSpeed_0`). A direction for strafing blends must use `GetGravityRelativeRotation` for the actor rotation, to match the gravity-space `Velocity`.

## Git

- Remote `origin`: `Matheus-Obando/GravityFieldsProject` on GitHub. `main` is the main branch.
- **Never create a commit or a new branch without asking the developer first**, and wait for an explicit yes. This includes commits and branches made as part of a larger task. Pushing follows the same rule.
- In the host project this repository is a submodule checked out on `main`. Make sure it is on a branch (`git switch main`), not a detached HEAD, before the developer commits.
- Version tags (`v0.1.0`, ...) match `VersionName` in `GravityFields.uplugin`.
