# Gravity Fields

An Unreal Engine 5 plugin for planetary gravity. Characters walk on planets, cubes, tubes, walls and ceilings; projectiles curve and crates fall towards whatever pulls them; and the camera follows.

![A small planet with characters standing all around it](Docs/Images/Planet.jpg)

Gravity comes from **gravity fields**: actors you place in the level. Each field has a shape that decides which way gravity pulls and an area where it applies. Everything is set up in the editor, and C++ is optional.

- **Eight ready-made fields**: sphere, cube, cylinder, disk, torus, spline, and two directional ones, in a box or in a cylinder.
- **Overlaps that make sense**: fields blend smoothly by distance, or one replaces the other by priority.
- **Characters**: walking, jumping and falling on any surface, built on Unreal's own Character Movement Component.
- **Projectiles and physics objects**: thrown objects, crates and ragdolls follow the same fields.
- **Camera, input and animation** that stay correct when "down" changes.
- **Editor tools** that draw gravity as arrows and moving waves.

**Designers:** start with the [Designer Guide (PDF)](Docs/GravityFields_DesignerGuide.pdf). It needs no programming.
**Programmers:** this page covers installation and use. The [technical documentation (PDF)](Docs/GravityFields_Documentation.pdf) explains how it works inside, with the math.
**In Brazilian Portuguese:** [Designer Guide (PDF)](Docs/GravityFields_DesignerGuide_pt-BR.pdf) and [technical documentation (PDF)](Docs/GravityFields_Documentation_pt-BR.pdf).

## Contents

- [Requirements](#requirements)
- [Installation](#installation)
- [Quick start](#quick-start)
- [The fields](#the-fields)
- [Where a field applies](#where-a-field-applies)
- [When fields overlap](#when-fields-overlap)
- [Leaving a field](#leaving-a-field)
- [Projectiles and physics objects](#projectiles-and-physics-objects)
- [Camera, input and animation](#camera-input-and-animation)
- [Seeing gravity in the editor](#seeing-gravity-in-the-editor)
- [Blueprint reference](#blueprint-reference)
- [C++](#c)
- [Multiplayer](#multiplayer)
- [Known limitations](#known-limitations)
- [Troubleshooting](#troubleshooting)
- [Example project](#example-project)

## Requirements

- Unreal Engine **5.8**.
- Visual Studio with the C++ tools for Unreal, because the plugin is distributed as source code.
- Windows (Win64). Other platforms have not been built.
- The engine's Enhanced Input plugin, which is enabled automatically.

The plugin is in beta (0.1.0): names and settings may still change between versions.

## Installation

1. Close the editor and place the plugin in your project's `Plugins` folder, so that `YourProject/Plugins/GravityFields/GravityFields.uplugin` exists. From the root of your project:

   ```
   git clone https://github.com/Matheus-Obando/GravityFieldsProject.git Plugins/GravityFields
   ```

   If your project uses Git, a submodule keeps the plugin's version tied to your project:

   ```
   git submodule add https://github.com/Matheus-Obando/GravityFieldsProject.git Plugins/GravityFields
   ```

2. If your project has only Blueprints, open it and add any C++ class first (**Tools > New C++ Class**), so that the project can compile the plugin.
3. Build the project, or open it and accept when the editor offers to rebuild the missing modules.
4. Check that **Gravity Fields** is enabled in **Edit > Plugins**.
5. In the Content Browser, open **Settings** and turn on **Show Plugin Content**. The ready-made fields are in `Plugins/Gravity Fields Content/Blueprints/Fields`.

To use the plugin from C++, also add the module to your `Build.cs`:

```csharp
PublicDependencyModuleNames.Add("GravityFields");
```

## Quick start

### 1. Set up the player

This is needed once per project.

1. Create a Blueprint with `GFThirdPersonCharacter` as its parent class. It comes with a camera, movement and input handling.
2. In the Blueprint, set:
   - the **Mesh** and its **Anim Class**;
   - under **Input**: **Default Mapping Contexts**, **Jump Action**, **Move Action**, **Look Action** and **Mouse Look Action**. In a project made from the Third Person template, use the assets in `Content/Input`: `IMC_Default`, `IMC_MouseLook`, `IA_Jump`, `IA_Move`, `IA_Look` and `IA_MouseLook`.
3. Open the animation Blueprint and set its parent to `GFCharacterAnimInstance` (**Class Settings > Parent Class**). See [Camera, input and animation](#camera-input-and-animation).
4. Create a Blueprint with `GFPlayerController` as its parent class. It turns the camera with gravity.
5. In your Game Mode, set the **Default Pawn Class** and the **Player Controller Class** to these two Blueprints.

If you already have a character Blueprint, open it and use **File > Reparent Blueprint** with `GFCharacter`: it adds the gravity movement and the foot sphere that finds the ground. If it handles its own movement input, also replace the directions given to **Add Movement Input** with those of **Get Gravity Relative Movement Directions**.

### 2. Make a planet

![A planet with its gravity field](Docs/Images/FirstPlanet.jpg)

1. Place a sphere mesh with a radius of 500 cm: the engine's basic Sphere at scale 10. Give it collision, and leave open space around it.
2. Drag **BP_SphereGravityField** into the level, at the center of the mesh.
3. Select its **GravityReference** component and set **Sphere Radius** to 800: the planet plus 300 cm of space around it where gravity pulls.
4. On the field, set **Surface Inset** to 300, the gap between that sphere and the ground. It matters where the planet's gravity [blends](#when-fields-overlap) with another field.
5. Turn on **Show Debug Arrows** on the field to see the result.
6. Play, and jump onto the planet. You can walk all the way around it.

## The fields

Drag one from `Plugins/Gravity Fields Content/Blueprints/Fields` into the level and resize it. The presets come with default sizes, so fit each one to its object.

| | Field | Gravity pulls | Use it for |
|---|---|---|---|
| <img src="Docs/Images/Field_Sphere.jpg" width="220"> | **BP_SphereGravityField** | towards the center | Planets, moons. Cut in half: domes. Inverted: the inside of a hollow sphere |
| <img src="Docs/Images/Field_Cube.jpg" width="220"> | **BP_CubeGravityField** | towards the nearest face, turning smoothly at the edges | Cube and box worlds |
| <img src="Docs/Images/Field_Cylinder.jpg" width="220"> | **BP_CylinderGravityField** | towards the axis, or straight at the flat ends | Drums, towers, logs. Inverted: tubes, ramps and curved corners |
| <img src="Docs/Images/Field_Disk.jpg" width="220"> | **BP_DiskGravityField** | towards a flat disk and around its rim | Round platforms with two sides |
| <img src="Docs/Images/Field_Torus.jpg" width="220"> | **BP_TorusGravityField** | towards a ring | Donut planets, flat rings, arches |
| <img src="Docs/Images/Field_Spline.jpg" width="220"> | **BP_SplineGravityField** | towards the nearest point of a curve | Pipes, roots, twisting paths |
| <img src="Docs/Images/Field_Directional.jpg" width="220"> | **BP_DirectionalGravityFieldBox**, **BP_DirectionalGravityFieldCylinder** | one way, along an arrow, inside a box or a cylinder | Walls, ceilings, gravity flip zones. Cylinder: round rooms, shafts, columns of air |

Every preset is a Blueprint of the same class, `GFGravityField`, with different components in it. You can make your own: create a Blueprint child of it, add one of the **Gravity Shape** components and, if you want, a volume.

Settings that every field has:

| Setting | What it does |
|---|---|
| **Enabled** | Turns the field on or off. **Set Enabled** changes it during play. |
| **Invert Gravity Direction** | Pushes instead of pulls, to walk on the inside of a shape. |
| **Gravity Strength** | Strength in cm/s². When unchecked, the World Settings gravity is used (980 by default). It is the same everywhere in the field. |
| **Priority**, **Blending** | Decide what happens [where fields overlap](#when-fields-overlap). |
| **Gravity After Leaving** | Decides what happens [when an object leaves the field](#leaving-a-field). |
| **View Alignment** | Decides how [the camera](#camera-input-and-animation) turns in the field. |

**Use only a part of a shape.** The sphere, cylinder, disk and torus have a **Sector Angle** on their gravity shape component, in degrees. 360 is the whole shape. On a sphere, 180 is a half sphere: only the side of the component's up (Z) pulls, and a smaller angle leaves a smaller cap. On the others it is a slice around the axis, centered on the component's forward (X). The part that is cut away gives no gravity, so other fields, or the normal gravity of the level, take over there.

**Shape your ground like the field.** Where gravity turns around an edge, the ground must turn with it. Round the edges of a cube, cylinder or disk mesh: sharp edges make the character lose its footing.

## Where a field applies

A field applies in one of these ways:

- **Inside its gravity shape.** The sphere, cube, cylinder and torus work like this. Make the shape larger than the object, to cover the object and the space around it.
- **Inside its gravity shape, grown by Reach.** **Reach** is a distance in cm beyond the shape's surface. A disk always needs it, because it is flat. Reach is measured to the middle of the character, so make it larger than half the character's height.
- **Inside a volume.** A Sphere, Box or Capsule Collision component on the field, or a Cylinder Gravity Shape. The spline and directional presets have one. The volume is only a shape in space: it never collides. If you use a Cylinder Gravity Shape as the volume of another shape, pick both on the field, in **Volume Component** and **Gravity Shape Component**, as **BP_DirectionalGravityFieldCylinder** does.
- **Volume and Reach together.** Both must agree.

A directional field has no surface, so it always needs a volume and ignores Reach.

**BP_CylinderGravityField** uses its own shape as the volume. To use Reach with it, clear **Volume Component** first.

**Fit Volume To Shape** resizes the volume to wrap the shape, which is useful after editing the points of a spline.

## When fields overlap

<img src="Docs/Images/Overlap_Blend.jpg" width="400"> <img src="Docs/Images/Overlap_Priority.jpg" width="400">

- **The highest Priority wins.** Use it to make one field replace another, such as a gravity flip zone on a planet.
- **Fields of equal Priority are blended.** The closer field counts more, so gravity turns gradually on the way from one planet to the next.

Where no field applies, the World Settings gravity takes over.

These settings tune a blend:

| Setting | What it does |
|---|---|
| **Surface Inset** | The distance between the gravity shape and the real ground, in cm. Set it when the shape is larger than the object: shape size minus ground size. For a cube of half-size 600 inside a shape of half-size 900, use 300. |
| **Blend Weight** | How much this field counts. 2 counts twice as much at the same distance. |
| **Blend Fade Distance** | How far inside its edge the field reaches its full weight, in cm. Larger values turn gravity more slowly on the way in. |

Do not blend a field that has **Invert Gravity Direction** on: give it a different Priority instead.

## Leaving a field

By default, a character that leaves every field goes back to the normal gravity of the level. **Gravity After Leaving** changes that for each field:

| Option | After leaving the field |
|---|---|
| **Use Project Default** | Follows **Keep Last Gravity Outside Fields** in **Project Settings > Plugins > Gravity Fields** (off by default). |
| **Keep** | The object keeps this field's gravity until it enters a field of the same or a higher Priority. |
| **Release** | This field's gravity ends at once. |
| **Keep Previous** | The object goes back to the gravity it was keeping before it entered this field. |

With these options, a room can have walls that are reached only through ramps:

![A ramp from the floor to a wall: orange is the ramp, blue is the field at its top, green is the field at the floor](Docs/Images/Leaving_Ramp.jpg)

| Field | Priority | Gravity After Leaving |
|---|---|---|
| Directional field that covers the room | 0 | Release |
| Ramp: a cylinder field with **Invert Gravity Direction** on | 2 | Keep Previous |
| Small directional field where the ramp meets the wall | 1 | Keep |
| Small directional field where the ramp meets the floor | 1 | Release |

The small fields overlap the ends of the ramp. A player who walks up the ramp stays on the wall, and one who steps off its side goes back to the last surface they stood on.

Call **Release Kept Gravity** when you teleport or respawn an object, or it takes the old gravity along.

## Projectiles and physics objects

- **Projectiles:** use the **GFProjectile Movement** component instead of Projectile Movement. It has the same settings, plus **Use Gravity Fields** and **Align Rotation To Gravity**. A fast enough projectile can orbit a planet. **Get Gravity Acceleration At** helps you predict a trajectory.
- **Physics objects:** add the **GFPhysics Gravity** component to an actor that has **Simulate Physics** on. **Gravity Scale** changes the pull of fields on that object. Each bone of a ragdoll gets the gravity of its own location.

An object without one of these components keeps falling straight down.

## Camera, input and animation

**Camera.** The `GFPlayerController` turns the camera with gravity. Its settings are **Rotate View With Gravity**, **Level View With Gravity**, **View Gravity Interp Speed** (how quickly it turns) and **View Gravity Rotation Rate** (a speed limit). Each field can change the behavior with **View Alignment**:

- **Follow Gravity**: the camera turns with the field. For planets, walls and ceilings.
- **Keep Current**: the camera keeps its angle. For gravity flips in side-scrolling sections.
- **Fixed**: the top of the screen is always **Fixed View Up**.

**Input.** **Get Gravity Relative Movement Directions** takes the control rotation and the gravity direction, and gives the forward and right directions for **Add Movement Input**. `GFThirdPersonCharacter` already uses it.

**Animation.** With normal gravity, animation Blueprints read the speed along the ground from X and Y, and the falling speed from Z. On a planet that is wrong. `GFCharacterAnimInstance` provides a **Velocity** that is already relative to gravity, along with **Ground Speed**, **Vertical Speed**, **Is Falling** and **Should Move**. After changing the parent class, remove the nodes of your event graph that set those variables, since the parent now fills them in.

**Movement.** The character's movement component has a **Gravity Fields** section:

| Setting | What it does |
|---|---|
| **Use Gravity Fields** | Off makes it a standard character. |
| **Max Gravity Rotation Rate** | Limits how fast gravity changes direction, in degrees per second. 0 changes it at once. |
| **Align To Gravity** | Keeps the character upright on the ground under it. |
| **Air Alignment Rotation Rate** | How fast the character turns upright in the air, in degrees per second. |
| **Gravity Flip Axis** | How it turns when gravity flips: a sideways roll (**Forward**) or a somersault (**Right**). |
| **Rotate Velocity With Gravity**, **Max Velocity Rotation Angle** | Make jumps follow the curve of a planet. |
| **Use Foot Sphere For Floor Checks** | Finds the ground with the small **Foot Sphere** instead of the capsule, for a steadier footing on curved ground. |

## Seeing gravity in the editor

<img src="Docs/Images/Debug_Box.jpg" width="400"> <img src="Docs/Images/Debug_Waves.jpg" width="400">

Left: a Gravity Debug Box across several fields, each with its own color. Right: the waves of a cube field.

- **Gravity Debug Box** (search for it in Place Actors): draws the final gravity inside a box, with priorities and blends included. **Show World Gravity** also draws gray arrows where no field applies, which reveals gaps. **Show Waves** adds waves; turn **Show Arrows** off to see them alone.
- **On each field**, under **Debug**: **Show Debug Arrows** and **Show Debug Waves** draw that field alone, wherever it applies.

Their settings come in three groups, on the box and on each field: **General** (what arrows and waves share, such as the axes they spread along), **Arrows** and **Waves**.

Both can be animated (this needs **Realtime** on in the viewport), flattened to a single layer along an axis, and shown during play. Neither appears in packaged games.

**Tools > Validate Data** also warns about fields that cannot work, such as a field without a gravity shape or one that applies nowhere.

## Blueprint reference

| Node | Where | What it does |
|---|---|---|
| **Get Gravity At Location** | anywhere | Direction, strength and field at a point |
| **Get Gravity Relative Movement Directions** | anywhere | Forward and right directions for movement input |
| **Get Gravity Relative Rotation**, **Get Gravity World Rotation** | anywhere | Convert rotations between the world and the current gravity |
| **Find Dominant Field** | `GFGravitySubsystem` | The field that counts most at a point |
| **Set Enabled** | field | Turns a field on or off |
| **Set Gravity Field**, **Clear Gravity Field** | movement and physics components | Force an object to follow one field, even from outside it |
| **Get Gravity Field**, **Has Gravity Field**, **Is Keeping Gravity** | movement and physics components | Which gravity the object follows now |
| **Release Kept Gravity** | movement and physics components | Forgets the gravity kept from a field that was left |
| **Set Cylinder Size**, **Set Disk Size**, **Set Torus Size** | gravity shapes | Resize a shape during play |

On a field's Blueprint, you can also override two functions:

- **Get Gravity Direction At**: your own gravity direction, instead of the shape's.
- **Get View Gravity Direction**: your own camera behavior in the field.

The gravity of an object comes from the first of these that applies: the field forced with **Set Gravity Field**, the gravity it keeps from a field it left, the fields at its location, and the World Settings gravity.

## C++

### Read gravity

```cpp
#include "GFGravityLibrary.h"

const FGFGravitySample Gravity = UGFGravityLibrary::GetGravityAtLocation(this, GetActorLocation());

const FVector Up = Gravity.GetUpDirection();
const FVector Pull = Gravity.GetGravityVector(); // Direction * strength, in cm/s².
```

### Your own character

Derive from `AGFCharacter`, which has the gravity movement and the foot sphere, or from `AGFThirdPersonCharacter`, which adds the camera and the input.

```cpp
#include "Characters/GFCharacter.h"
#include "GFGravityLibrary.h"
#include "Movement/GFCharacterMovementComponent.h"

void AMyCharacter::Move(const FVector2D& Input)
{
	FVector Forward;
	FVector Right;
	UGFGravityLibrary::GetGravityRelativeMovementDirections(GetControlRotation(), GetGravityDirection(), Forward, Right);

	AddMovementInput(Forward, Input.Y);
	AddMovementInput(Right, Input.X);
}

void AMyCharacter::MoveToCheckpoint(const FVector& Destination, const FRotator& Rotation)
{
	TeleportTo(Destination, Rotation);

	// Without this, the character takes along the gravity it was keeping.
	GetGravityMovementComponent()->ReleaseKeptGravity();
}
```

If your character cannot change its parent class, replace only the movement component. It then finds the ground with the capsule instead of the foot sphere:

```cpp
AMyCharacter::AMyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UGFCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
}
```

### Your own gravity shape

A gravity shape is a component that implements `IGFGravityShape`. This one pulls towards its center and sideways at the same time, like a whirlpool:

```cpp
#include "Components/SceneComponent.h"
#include "Shapes/GFGravityShape.h"
#include "WhirlpoolGravityShapeComponent.generated.h"

UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent))
class UWhirlpoolGravityShapeComponent : public USceneComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;

	// No surface to measure distances from, so the field needs a volume and ignores Reach.
	virtual bool HasSurface() const override { return false; }
	virtual FBox GetReachBounds(double Reach) const override { return FBox(ForceInit); }

	/** How much gravity pulls sideways compared to how much it pulls inwards. 0 pulls straight to the center. */
	UPROPERTY(EditAnywhere, Category = "Whirlpool")
	double SidewaysPull = 0.5;
};
```

```cpp
bool UWhirlpoolGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	const FVector ToCenter = GetComponentLocation() - WorldLocation;
	const FVector Sideways = FVector::CrossProduct(GetUpVector(), ToCenter);

	OutResult.Direction = (ToCenter + Sideways * SidewaysPull).GetSafeNormal();

	// False where there is no clear direction, here the exact center.
	return !OutResult.Direction.IsZero();
}
```

Add it to a Blueprint child of `GFGravityField`, together with a Sphere Collision component as the volume.

Rules for a shape:

- The answer must depend only on the location and on the component's own transform and settings. Do not use time, random numbers or anything stored between calls: character movement replays its moves, and the client and the server must agree.
- `Direction` must have a length of 1.
- A shape with a surface returns `true` from `HasSurface`, fills in `SignedDistance` (negative inside) and returns from `GetReachBounds` a box that holds everything within `Reach` of that surface.

Write a shape rather than overriding `GetGravityDirectionAt_Implementation` in a C++ field: only Blueprint overrides of that function are used.

## Multiplayer

Gravity depends only on the location of an object and on the fields around it, so the client and the server calculate the same gravity without extra traffic. Character prediction works as with the engine's movement component, and server corrections include the gravity a character is keeping.

Changes made during play are **not** replicated: call **Set Enabled**, **Set Gravity Field** and similar functions on the server and on the clients.

## Known limitations

- Gravity has the same strength everywhere in a field. It does not weaken with distance.
- A character that lands with only the rim of its capsule on a ledge can stay in the falling state until it moves away.
- After a teleport between places with different gravity, the camera can look tilted for a moment if the control rotation was already set for the destination.
- A very fast object can pass through a thin field without being affected.
- Physics objects in custom Chaos gravity groups and Geometry Collections are not supported.
- Unreal's Kill Z still works on the world's Z axis. If players walk below that height, lower **Kill Z** in World Settings.
- There is no AI navigation on curved ground.
- Every field is tested for every object that asks for gravity, so the cost grows with the number of fields in the level.

## Troubleshooting

| Problem | What to check |
|---|---|
| The character ignores the field | Does its class derive from `GFCharacter`? Is **Use Gravity Fields** on? Is the field **Enabled**, and does it reach the character? Turn on **Show Debug Arrows**: they appear only where the field applies. |
| **Reach** does nothing | The field has the gravity shape itself as its **Volume Component** (clear it), or it is directional (resize its volume). |
| The disk field does nothing | Set **Reach** to more than half the character's height. |
| The character walks in the wrong direction | Movement input must use **Get Gravity Relative Movement Directions**. |
| The camera stays level with the world | The Game Mode must use a `GFPlayerController`. |
| Walk and fall animations look wrong on walls | Use `GFCharacterAnimInstance` as the parent of the animation Blueprint. |
| The character stumbles on the edges of a cube | Round the edges of the mesh, and check **Edge Roundness** on the gravity shape. |
| The character keeps an old gravity after a respawn | Call **Release Kept Gravity**. |
| A crate falls straight down | Add the **GFPhysics Gravity** component to it. |
| The debug arrows do not move | Turn on **Realtime** in the viewport. |
| Nothing is drawn, or the Debug Box turned red | There are too many arrows: raise the spacing or make the box smaller. |

## Example project

[GravityProject](https://github.com/Matheus-Obando/GravityProject) is a test project that uses the plugin. You do not need it to use GravityFields: open it to see the plugin at work. Its levels show each type of field, overlapping fields, a room with ramps and a hollow planet.
