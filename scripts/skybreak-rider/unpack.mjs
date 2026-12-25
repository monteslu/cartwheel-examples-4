import { NodeIO } from '@gltf-transform/core';
import { ALL_EXTENSIONS } from '@gltf-transform/extensions';
import { MeshoptDecoder } from 'meshoptimizer';
import fs from 'node:fs';
await MeshoptDecoder.ready;
const io = new NodeIO()
  .registerExtensions(ALL_EXTENSIONS)
  .registerDependencies({ 'meshopt.decoder': MeshoptDecoder });
for (const id of ['cyclist', 'mtb']) {
  const g = (await io.read(id + '.glb')).getRoot();
  let meshes = [],
    joints = {};
  for (const tex of g.listTextures())
    if (tex.getName().includes('color'))
      fs.writeFileSync(id + '.ktx2', tex.getImage());
  for (const node of g.listNodes()) {
    let name = node.getName(),
      m = node.getMesh();
    joints[name] = node.getWorldMatrix();
    if (!m) continue;
    for (const p of m.listPrimitives()) {
      let attr = {};
      for (const k of p.listSemantics()) {
        const a = p.getAttribute(k);
        attr[k] = Array.from({ length: a.getCount() }, (_, i) =>
          a.getElement(i, []),
        );
      }
      const mat = p.getMaterial();
      meshes.push({
        name,
        ...attr,
        idx: Array.from(p.getIndices().getArray()),
        col: mat.getBaseColorFactor(),
        map: !!mat.getBaseColorTexture(),
      });
    }
  }
  let skin = g.listSkins()[0];
  fs.writeFileSync(
    id + '.json',
    JSON.stringify({
      meshes,
      joints,
      bones: skin?.listJoints().map((x) => x.getName()),
      ib: skin
        ?.listJoints()
        .map((_, i) => skin.getInverseBindMatrices().getElement(i, [])),
    }),
  );
}
