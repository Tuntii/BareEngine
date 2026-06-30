# ECS Archetype Storage (M1)

## Problem

M0 stored transforms in a flat SoA vector. M1 needs entity names, hierarchy, mesh, and script components for editor workflows.

## Approach

`World` uses a slot table (`std::vector<EntitySlot>`) indexed by `EntityId`. Each slot tracks alive state, parent/children links, and optional components. Destroy orphans children to keep sibling entities editable.

## Key files

- `engine/ecs/include/bare/ecs/world.hpp`
- `engine/ecs/src/world.cpp`
- `engine/ecs/src/scene_serializer.cpp`