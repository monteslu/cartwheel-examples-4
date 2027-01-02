# Skybreak rider assets

The cart includes the baked meshes. No extra tools are needed to build the game.
The [Cyclist](https://tevy.dev/models/cyclist) and
[Mountain bicycle](https://tevy.dev/models/mountain-bicycle) are by tevy,
both released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

To change the pose, use a scratch directory with a copy of `unpack.mjs`, `guards.py`, `shell.py`, `cockpit.py`, `nohands.py`, `occlusion.py` and
`pose.py`. Download the version 1 LOD0 files from the model pages above as
`cyclist.glb` and `mtb.glb`. The bake was tested with Python 3.12, NumPy, Pillow and embreex 4.4.0.post1.
These are the Node packages used to decode the meshes and KTX2 maps.

```sh
npm install @gltf-transform/core@4.5.1 @gltf-transform/extensions@4.5.1 meshoptimizer@1.3.0 basisu@1.16.3
node unpack.mjs
for name in cyclist mtb; do
  node_modules/.bin/basisu -unpack -file "$name.ktx2" -no_ktx
  cp "${name}_unpacked_rgb_BC7_RGBA_0_0_0000.png" "$name.png"
done
python3 pose.py --hands
python3 occlusion.py ride.bin shaded.bin
```

Copy `nohands.bin` into `games/skybreak/assets/` with the corresponding mesh.
It contains thirteen samples from a closed grip to full arm extension.
The first three streams hold changes to the pedalling pose. Two more
give the glove and lever positions on the bike and in the helmet view.

Copy `shaded.bin` to `games/skybreak/assets/ride.bin` alongside `cyclist.png` and `mtb.png`.
The shadow pass traces the upper hemisphere at each vertex. It averages
six rider poses and treats the bike separately to keep a moving leg from
leaving a permanent shadow on the crank. Always start with the fresh pose
output so the shadow is applied only once.
The custom jersey uses a separate texture. The bake splits its triangles
from the rest of the body before posing. Chest, back and sleeve seams split
the texture coordinates while sharing identical motion. The front plate
sits higher than the back number in a racing crouch. The hips, feet
and grips constrain the skeleton. Two-link inverse kinematics positions
the elbows and knees. The bake has four 24-sample crank revolutions for
pedalling, bracing, balancing a manual behind the saddle and folding
low over the stem. On a second or third flip the elbows come back and
the knees turn outward. The rider opens up from the recorded release
tick. All four stances share a crank angle, including the transition
into the last turn. The two ends of each forearm and calf are checked
against the solved joint positions at all 96 samples.
The pedals and wheels animate independently. Keep the order of the
parts in sync with `games/skybreak/src/cyclist.inc`.
The penultimate mesh holds the full-face shell, vented peak, goggles and
chin guard. The peak has two faces, four open ducts, rims and side hinges.
The mesh has one bind pose followed by 96 column-major float32 matrices.
Each places it on the head for one pedal sample. The occlusion bake uses
the same matrices. The cart blends them with the same weights as the
skinned neck, then applies the rider's turn and lean in `helmet.inc`.
Use unit normals before packing to preserve highlights on the small fittings.
The first UV component marks the glass and the second its height on the lens.
The material samples the course panorama along the reflected view ray.
The last mesh holds the socks, fitted guards and sleeves. The elbow guard
and wrist cuff anchor the stretch panels. Mirrored seams and folds cover
the arm all the way into the glove. On the untextured cockpit mesh the
V coordinate tags gloves with -1 and the carbon bar with -2. This separates
the fabric highlight and Showdown inlays from the levers and cables.
The bake uses the same triangle order for every sample so the four stances can blend.

Each part stores a shared RGB albedo after the UVs. Each pose contains signed
16-bit positions and signed 8-bit normals, both with the Z axis flipped.
Albedo and each pose end at a four-byte boundary. The cart loads each moving
vertex into three neighbouring texels. The first two carry the high and low
bytes of the positions. The third carries the normal. Both riders use the
same atlas. The 23 rows per sample allow 23,552 deforming vertices
across the suit, jersey and guards. The rigid helmet stays outside the atlas. The light and camera passes use the same interpolation
between four poses at a time, including the transition into a manual.

After the mesh data, two byte arrays store the head rotation weights of
the suit and jersey in vertex order. Each has one byte per vertex, with
255 representing the full head rotation. The jaw follows the head under
the chin guard. The neck blends into the shoulders. The rigid shell uses
the complete rotation in all four stances.

A final byte per suit vertex selects the trail shorts fabric. A value of one
uses the panel colour and the baked occlusion. Zero keeps the original texture.
The dropper compresses 179 mm for the descent. A narrower saddle sits
forward on the rails. The inner leg fabric compresses around the flared
part of the seat while the outer seam stays loose. The normals follow
both changes in the fabric. Each pose also checks the leg radius inside
the ribbed socks.

The forward and rearward ends of a manual can both clear the saddle
even if a linear blend between them cuts through it. In `sbride.mjs`,
`pedalCycle` raises the hips along a 40 mm arc as the rider shifts back.
The lift ends before the hands or shoes. It applies to the shadow pass
as well as the visible rider.

Run `node tests/skybreak-kit.mjs` from the repository root to check the
binary layout, packed normals, goggle edges and alignment of the helmet
with the rider's head at all 96 samples. It also projects the saddle and
clothing triangles onto a 1 mm grid for the four poses and intermediate
blends at each pedal angle.

## Helmet camera

The pose bake uses the same grip, glove and lever profiles as the helmet
camera. In the outside views the hands stay fixed to the bar, the sleeves end
inside the cuffs and the hoses run down the fork. Those views use fewer
cross sections and omit the helmet camera's partial fork.

Rebuild the 3D handlebar, gloves and fork with the same Python environment.

```sh
python3 scripts/skybreak-rider/cockpit.py games/skybreak/assets/cockpit.bin
```

The model is in millimetres. Cross sections define the shaped carbon bar,
grips, levers, bent fingers, seams and sleeves. The cuffs extend through
the elbow pads for side views. The signed 16-bit coordinates use 44
steps per millimetre, matching the scale in `controls.inc`.
The bake sends 96 rays from
each vertex for contact shadows. The drawing code keeps the bar and hardware
in the same material with individual values for roughness, metal and fabric.
The second pose moves the finger and lever together. A separate weight
controls flex along each hose. The old [image reference](bars-reference.png)
was made with OpenAI image generation and stays out of the cart.
