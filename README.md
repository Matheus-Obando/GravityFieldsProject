# GravityFieldsProject

## Character template

The plugin comes with a character that is ready to walk on gravity fields. In the Content Browser, open **Settings** and turn on **Show Plugin Content** to see it, in `GravityFields Content/Blueprints/Characters`:

| Asset | What it is |
| --- | --- |
| `BP_GravityCharacter` | Third person character with the mannequin, its animations, a camera and the input already set. |
| `BP_GravityPlayerController` | Player controller that keeps the camera and the look input relative to gravity. |
| `BP_GravityGameMode` | Game Mode that uses both. |

**To play with it:** in **World Settings > Game Mode**, set **GameMode Override** to `BP_GravityGameMode`, place a Player Start and press Play.

**To make your own character:**

- **Inherit from it** (recommended): right-click `BP_GravityCharacter` and choose **Create Child Blueprint Class**. Your character keeps getting the plugin's updates, and you change only what you need, such as the mesh, the speeds or the camera.
- **Duplicate it**: copy the Blueprint to your project's `Content` folder. The copy is independent from the plugin.

Then create a child of `BP_GravityGameMode` and set **Default Pawn Class** to your character. Do not edit the assets inside the plugin: an update of the plugin would overwrite your changes.

**Controls:** WASD, arrow keys or left stick to move, mouse or right stick to look, Space or the gamepad's bottom face button to jump.

**Your own mesh:** set the mesh and its animation Blueprint in your character. An animation Blueprint made for another character works on gravity fields after you change its parent class to **GF Character Anim Instance**.

**Limits:** the template has idle, forward walk, forward run, jump, fall and land animations. It has no animations for walking sideways or backwards, so a character that does not turn towards where it moves needs its own.

The mannequin and the input assets are Unreal Engine sample content. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
