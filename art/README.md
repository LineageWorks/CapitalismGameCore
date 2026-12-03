# Furniture Scenario Assets

Open `blender/furniture_blockout.blend` to work on the layout. The camera
shows the timber works, textile mill, chair works, and furniture store.
The road, loading yards, truck, and chairs give the buildings a sense of
scale. The textile mill, chair works, and store use placeholder geometry.

Open `blender/timber_factory.blend` to edit the pilot model. Expand the
`TimberFactory` object in the Outliner for the shell, sawtooth roof,
loading bay, signs, and log pile. The shell is 14 by 10 meters, with the
asset origin at ground level in its center. The front faces Blender's
`-Y` axis and faces `+Z` in the glTF export.

The model export is `godot/assets/models/timber_factory.glb`. To export
your own edit, save your Blender source, convert the sign lettering to a
mesh in an export copy, then export as glTF Binary with Y Up and Apply
Modifiers enabled.

Run the following from the repository root to regenerate the starter
geometry and camera preview. This overwrites both Blender files, the GLB,
and the preview, so save manual edits to a separate copy before running it.

```sh
blender --background --factory-startup --python-exit-code 1 --python art/blender/build_furniture_assets.py
```

See `previews/furniture_blockout.png` for the current camera view.
