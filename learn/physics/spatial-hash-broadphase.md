# Spatial Hash & Portal Triggers (M2)

M2 adds lightweight physics helpers before a full broadphase:

- `HeightmapTerrain` stores raw float height grids with brush mutation and `.raw` round-trip I/O.
- `point_in_sphere` resolves portal entry tests against player transforms during Play mode.

`ZonePlayManager` owns zone transitions and spawn-table mob instantiation; portals use ECS `Portal` components plus zone JSON definitions under `data/zones/`.