// Identical pad sequence for the three camera reel and the opening
// of Clean Sweep. The caller handles snapshots and camera switches.
import assert from 'node:assert/strict';
const pedal = { south: true },
  jump = { ...pedal, west: true },
  left = { ...pedal, left: true },
  right = { ...pedal, right: true };
const inside = { ...right, north: true },
  outside = { ...left, north: true },
  pump = { ...pedal, down: true };
export async function skyline(ride, camera, tour) {
  const glance = (rx, ry) => ({ axes: { rx, ry } });
  const high = camera || tour ? glance(0.17, -0.25) : glance(-0.26, 0.14);
  const look = camera || tour ? glance(-0.52, -0.16) : glance(-0.44, 0.25);
  for (const t of [290, 346, 389, 415, 432, 443, 446]) await ride(t);
  await ride(450, jump);
  await ride(463);
  for (const t of [477, 496, 502]) await ride(t, { ...outside, ...high });
  await ride(515, { ...pedal, ...high });
  await ride(531);
  await ride(543, { ...jump, down: true });
  await ride(557, { ...jump, down: true });
  await ride(560, jump);
  await ride(573, jump);
  await ride(593, { ...jump, ...look });
  for (let i = 0; i < 8; i++) {
    const a = 597 + 12 * i,
      pan = i < 6 ? look : {};
    await ride(a, { ...pedal, ...pan }, i === 4);
    await ride(a + 8, { ...jump, ...pan }, i % 2 === 0 || i === 7);
  }
  await ride(702);
  await ride(724);
  await ride(806);
  await ride(836, right);
  await ride(850, right);
  const bank = await ride(866, inside);
  await ride(882, inside);
  await ride(888, inside);
  await ride(894, left);
  await ride(911, left);
  await ride(923);
  await ride(939, outside);
  await ride(955, outside);
  await ride(964, outside);
  const exit = await ride(969, right);
  await ride(989, right);
  await ride(1005);
  await ride(1019, { ...pedal, ...glance(-0.36, 0.22) });
  await ride(1052, { ...pedal, ...glance(-0.36, 0.22) });
  if (bank && exit) {
    assert.ok(bank.bankHeight > 0.83 && bank.x > 2.32);
    assert.ok(exit.skidCount === 2 && exit.x < -2.08);
  }
  await ride(1107);
  await ride(1151);
  await ride(1174, left);
  await ride(1194, left);
  await ride(1197, jump);
  await ride(1212);
  const spin = camera ? glance(-0.64, -0.28) : glance(-0.28, 0.23);
  await ride(1231, { ...inside, ...spin });
  await ride(1246, { ...inside, ...spin });
  await ride(1258, { ...pedal, ...spin });
  await ride(1269);
  await ride(1294, pump);
  await ride(1316, pump);
  await ride(1344);
}
